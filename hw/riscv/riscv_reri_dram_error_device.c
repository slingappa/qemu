/*
 * RISC-V RERI DRAM Error Device Emulation
 *
 * Copyright (c) 2026 Qualcomm, Inc.
 *
 * Author: Hrishikesh Karanjikar <hkaranji@qti.qualcomm.com>
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 2 or
 * (at your option) any later version.
 */

#include "qemu/osdep.h"
#include "qemu/coroutine.h"
#include "qemu/log.h"
#include "qapi/error.h"
#include "hw/core/sysbus.h"
#include "hw/core/irq.h"
#include "hw/riscv/riscv_reri_dram_error_device.h"

#define RERI_DRAM_VENDOR_ID     0x2dd3
#define RERI_DRAM_IMP_ID        0xd23d
#define RERI_DRAM_NR_RECORDS    1

/* Enable RERI DRAM debug output */
#define DEBUG_RERI_DRAM 1
#define RERI_DEBUG(fmt, ...) do { if (DEBUG_RERI_DRAM) \
                  qemu_log_mask(LOG_GUEST_ERROR, "===== [%s:%d] " fmt, \
                  __func__, __LINE__, ##__VA_ARGS__); } while(0)

static void coroutine_fn riscv_reri_dram_error_inject(void *opaque);

static uint8_t riscv_reri_dram_error_code(const DRAMError *dram_err)
{
    switch (dram_err->type) {
    case DRAM_ERROR_SINGLE_BIT:
    case DRAM_ERROR_ADDRESS_DECODER:
        return RERI_EC_SBE;
    case DRAM_ERROR_MULTI_BIT:
    case DRAM_ERROR_BURST:
    case DRAM_ERROR_HARD_CELL:
        return RERI_EC_SMD;
    case DRAM_ERROR_RETENTION:
    case DRAM_ERROR_ACCESS_DISTURB:
        return RERI_EC_SMS;
    case DRAM_ERROR_NONE:
    default:
        return RERI_EC_SMU;
    }
}

int riscv_reri_dram_error_device_inject(void *opaque, const DRAMError *dram_err)
{
    RiscvReriDramErrorDevice *s = opaque;
    RiscvReriStatus sts = { 0 };
    uint64_t info = 0;
    int rc;

    RERI_DEBUG("Start\n");

    if (!dram_err) {
        return EINVAL;
    }

    if (dram_err->severity == DRAM_ERROR_SILENT) {
        return EINVAL;
    }

    if (dram_err->severity == DRAM_ERROR_CORRECTABLE) {
        sts.ce = 1;
    } else {
        sts.ue = 1;
    }

    sts.at = 3;
    sts.tt = RERI_TT_EXPLICIT_WRITE;
    sts.iv = 1;
    sts.siv = 1;
    sts.ec = riscv_reri_dram_error_code(dram_err);
    RERI_DEBUG("sts.ec : %d\n", sts.ec);
    sts.scrub = (sts.ec == RERI_EC_SMS);

    info = ((uint64_t)(uint16_t)dram_err->bank_id << 48) |
           ((uint64_t)(uint16_t)dram_err->row_id << 32) |
           ((uint64_t)(uint16_t)dram_err->column_id << 16) |
           (uint64_t)(uint16_t)dram_err->chip_id;

    qemu_mutex_lock(&s->lock);
    rc = riscv_reri_do_inject(&s->err_bank.records[0], sts,
                              dram_err->base_addr, info);
    qemu_mutex_unlock(&s->lock);

    RERI_DEBUG("End\n");
    return rc;
}

static MemTxResult riscv_reri_dram_error_read_impl(void *opaque, hwaddr addr,
                                                   uint64_t *data, unsigned size,
                                                   MemTxAttrs attrs)
{
    RiscvReriDramErrorDevice *s = opaque;
    int error;

    RERI_DEBUG("Start\n");
    if (attrs.user) {
        return MEMTX_ERROR;
    }

    qemu_mutex_lock(&s->lock);
    error = riscv_reri_read(&s->err_bank, addr, data, size);
    qemu_mutex_unlock(&s->lock);
    RERI_DEBUG("addr: 0x%lx, data: 0x%lx, size: %u\n", addr, *data, size);
    if (error != 0) {
        return MEMTX_ERROR;
    }

    RERI_DEBUG("End\n");
    return MEMTX_OK;
}

static MemTxResult riscv_reri_dram_error_write_impl(void *opaque, hwaddr addr,
                                                    uint64_t val64,
                                                    unsigned int size,
                                                    MemTxAttrs attrs)
{
    RiscvReriDramErrorDevice *s = opaque;
    bool inject = false;
    bool clrsts = false;
    int error;

    RERI_DEBUG("Start\n");
    if (attrs.user) {
        return MEMTX_ERROR;
    }

    RERI_DEBUG("addr: 0x%lx, val64: 0x%lx, size: %u\n", addr, val64, size);
    qemu_mutex_lock(&s->lock);
    error = riscv_reri_write(&s->err_bank, addr, val64, size, &inject, &clrsts);
    qemu_mutex_unlock(&s->lock);
    if (error) {
        return MEMTX_ERROR;
    }

    if (inject) {
        if (s->w.to_wake != NULL) {
            RERI_DEBUG("qemu_co_sleep_wake \n");
            qemu_co_sleep_wake(&s->w);
        } else {
            RERI_DEBUG("qemu_coroutine_enter_if_inactive \n");
            qemu_coroutine_enter_if_inactive(s->co);
        }
    }

    if (clrsts) {
        RERI_DEBUG("qemu_irq_lower\n");
        qemu_irq_lower(s->irqs[RISCV_RERI_DRAM_IRQ_HIGH_PRIORITY]);
    }

    RERI_DEBUG("End\n");
    return MEMTX_OK;
}

static void coroutine_fn riscv_reri_dram_error_inject(void *opaque)
{
    RiscvReriDramErrorDevice *s = opaque;
    RiscvReriErrorRecord *record;
    int rc;

    RERI_DEBUG("Start\n");
    record = &s->err_bank.records[0];

    qemu_mutex_lock(&s->lock);
    rc = riscv_error_injection_tick(record);
    while (rc == RISCV_RERI_INJECT_WAIT) {
        RERI_DEBUG("RISCV_RERI_INJECT_WAIT\n");
        qemu_mutex_unlock(&s->lock);
        qemu_co_sleep_ns_wakeable(&s->w, QEMU_CLOCK_VIRTUAL, 1000000);
        qemu_mutex_lock(&s->lock);
        rc = riscv_error_injection_tick(record);
    }
    qemu_mutex_unlock(&s->lock);

    if (rc == RISCV_RERI_INJECT_LOW || rc == RISCV_RERI_INJECT_HIGH) {
        RERI_DEBUG("Inject high priority interrupt\n");
        qemu_irq_raise(s->irqs[RISCV_RERI_DRAM_IRQ_HIGH_PRIORITY]);
    }
    RERI_DEBUG("End\n");
}

static const MemoryRegionOps riscv_reri_dram_error_ops = {
    .read_with_attrs = riscv_reri_dram_error_read_impl,
    .write_with_attrs = riscv_reri_dram_error_write_impl,
    .endianness = DEVICE_LITTLE_ENDIAN,
    .valid = {
        .min_access_size = 1,
        .max_access_size = 8,
    },
    .impl = {
        .min_access_size = 1,
        .max_access_size = 8,
    },
};

static void riscv_reri_dram_error_realize(DeviceState *dev, Error **errp)
{
    RiscvReriDramErrorDevice *s = RISCV_RERI_DRAM_ERROR_DEVICE(dev);

    RERI_DEBUG("Start\n");
    RERI_DEBUG("qdev_init_gpio_out\n");
    qdev_init_gpio_out(dev, s->irqs, RISCV_RERI_DRAM_ERROR_IRQS);

    memset(&s->err_bank, 0, sizeof(s->err_bank));
    riscv_reri_register_init(&s->err_bank, RERI_DRAM_VENDOR_ID,
                             RERI_DRAM_IMP_ID, RERI_DRAM_NR_RECORDS);

    RERI_DEBUG("record[0] base          : 0x%lx\n", (uintptr_t)&s->err_bank.records[0]);
    RERI_DEBUG("record size             : 0x%zx\n", sizeof(RiscvReriErrorRecord));

    RERI_DEBUG("Vendor ID: 0x%x\n", s->err_bank.vendor_n_imp_id.vendor_id);
    RERI_DEBUG("Imp ID: 0x%x\n", s->err_bank.vendor_n_imp_id.imp_id);

    memory_region_init_io(&s->iomem, OBJECT(dev), &riscv_reri_dram_error_ops,
                          s, TYPE_RISCV_RERI_DRAM_ERROR_DEVICE,
                          RISCV_RERI_DRAM_ERROR_DEV_SIZE);
    sysbus_init_mmio(SYS_BUS_DEVICE(dev), &s->iomem);
    RERI_DEBUG("sysbus_init_irq RISCV_RERI_DRAM_IRQ_HIGH_PRIORITY\n");
    sysbus_init_irq(SYS_BUS_DEVICE(dev),
                    &s->irqs[RISCV_RERI_DRAM_IRQ_HIGH_PRIORITY]);

    s->co = qemu_coroutine_create(riscv_reri_dram_error_inject, s);
    qemu_mutex_init(&s->lock);
    RERI_DEBUG("End\n");
}

static void riscv_reri_dram_error_reset(Object *obj, ResetType type)
{
    RiscvReriDramErrorDevice *s = RISCV_RERI_DRAM_ERROR_DEVICE(obj);

    RERI_DEBUG("Start\n");
    memset(&s->err_bank.records[0], 0, sizeof(s->err_bank.records[0]));
    RERI_DEBUG("End\n");
}

static void riscv_reri_dram_error_class_init(ObjectClass *klass,
                                             const void *data)
{
    DeviceClass *dc = DEVICE_CLASS(klass);
    ResettableClass *rc = RESETTABLE_CLASS(klass);

    RERI_DEBUG("Start\n");
    dc->realize = riscv_reri_dram_error_realize;
    rc->phases.enter = riscv_reri_dram_error_reset;
    RERI_DEBUG("End\n");
}

static const TypeInfo riscv_reri_dram_error_info = {
    .name = TYPE_RISCV_RERI_DRAM_ERROR_DEVICE,
    .parent = TYPE_SYS_BUS_DEVICE,
    .instance_size = sizeof(RiscvReriDramErrorDevice),
    .class_init = riscv_reri_dram_error_class_init,
};

DeviceState *riscv_reri_dram_error_device_create(hwaddr addr)
{
    DeviceState *dev = qdev_new(TYPE_RISCV_RERI_DRAM_ERROR_DEVICE);

    RERI_DEBUG("Start\n");
    assert(!(addr & 0x3));

    RERI_DEBUG("Creating RERI DRAM error device at address: 0x%lx\n", addr);
    sysbus_realize_and_unref(SYS_BUS_DEVICE(dev), &error_fatal);
    sysbus_mmio_map(SYS_BUS_DEVICE(dev), 0, addr);

    RERI_DEBUG("End\n");
    return dev;
}

static void riscv_reri_dram_error_device_register_types(void)
{
    type_register_static(&riscv_reri_dram_error_info);
}

type_init(riscv_reri_dram_error_device_register_types);
