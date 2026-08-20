/*
 * RISC-V RERI DRAM Error Device Emulation
 *
 * Copyright (c) Qualcomm Technologies, Inc. and/or its subsidiaries.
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
#include "hw/riscv/riscv_reri_dram_dev.h"

#define RERI_DRAM_VENDOR_ID     0x2dd3
#define RERI_DRAM_IMP_ID        0xd23d
#define RERI_DRAM_NR_RECORDS    1

#define DRAM_ERROR_INFO_BANK_SHIFT    48
#define DRAM_ERROR_INFO_ROW_SHIFT     32
#define DRAM_ERROR_INFO_COLUMN_SHIFT  16

#define DRAM_ERROR_INFO_BANK(_bank_id) \
    ((uint64_t)(uint16_t)(_bank_id) << DRAM_ERROR_INFO_BANK_SHIFT)

#define DRAM_ERROR_INFO_ROW(_row_id) \
    ((uint64_t)(uint16_t)(_row_id) << DRAM_ERROR_INFO_ROW_SHIFT)

#define DRAM_ERROR_INFO_COLUMN(_column_id) \
    ((uint64_t)(uint16_t)(_column_id) << DRAM_ERROR_INFO_COLUMN_SHIFT)

#define DRAM_ERROR_INFO_CHIP(_chip_id) \
    (uint64_t)(uint16_t)(_chip_id)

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

int riscv_reri_dram_dev_inject(void *opaque, const DRAMError *dram_err)
{
    RiscvReriDramDev *s = opaque;
    RiscvReriStatus sts = { 0 };
    uint64_t info = 0;
    int rc;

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
    sts.scrub = (sts.ec == RERI_EC_SMS);

    info = DRAM_ERROR_INFO_BANK(dram_err->bank_id) |
           DRAM_ERROR_INFO_ROW(dram_err->row_id) |
           DRAM_ERROR_INFO_COLUMN(dram_err->column_id) |
           DRAM_ERROR_INFO_CHIP(dram_err->chip_id);

    qemu_mutex_lock(&s->lock);
    rc = riscv_reri_do_inject(&s->err_bank.records[0], sts,
                              dram_err->base_addr, info);
    qemu_mutex_unlock(&s->lock);

    return rc;
}

static MemTxResult riscv_reri_dram_dev_read_impl(void *opaque, hwaddr addr,
                                                   uint64_t *data, unsigned size,
                                                   MemTxAttrs attrs)
{
    RiscvReriDramDev *s = opaque;
    int error;

    if (attrs.user) {
        return MEMTX_ERROR;
    }

    qemu_mutex_lock(&s->lock);
    error = riscv_reri_read(&s->err_bank, addr, data, size);
    qemu_mutex_unlock(&s->lock);

    if (error != 0) {
        return MEMTX_ERROR;
    }

    return MEMTX_OK;
}

static MemTxResult riscv_reri_dram_dev_write_impl(void *opaque, hwaddr addr,
                                                    uint64_t val64,
                                                    unsigned int size,
                                                    MemTxAttrs attrs)
{
    RiscvReriDramDev *s = opaque;
    bool inject = false;
    bool clrsts = false;
    int error;

    if (attrs.user) {
        return MEMTX_ERROR;
    }

    qemu_mutex_lock(&s->lock);
    error = riscv_reri_write(&s->err_bank, addr, val64, size, &inject, &clrsts);
    qemu_mutex_unlock(&s->lock);
    if (error) {
        return MEMTX_ERROR;
    }

    if (inject) {
        if (s->w.to_wake != NULL) {
            qemu_co_sleep_wake(&s->w);
        } else {
            qemu_coroutine_enter_if_inactive(s->co);
        }
    }

    if (clrsts) {
        qemu_irq_lower(s->irqs[RISCV_RERI_DRAM_IRQ_LOW_PRIORITY]);
    }

    return MEMTX_OK;
}

static void coroutine_fn riscv_reri_dram_error_inject(void *opaque)
{
    RiscvReriDramDev *s = opaque;
    RiscvReriErrorRecord *record;
    int rc;

    record = &s->err_bank.records[0];

    qemu_mutex_lock(&s->lock);
    rc = riscv_error_injection_tick(record);
    while (rc == RISCV_RERI_INJECT_WAIT) {
        qemu_mutex_unlock(&s->lock);
        qemu_co_sleep_ns_wakeable(&s->w, QEMU_CLOCK_VIRTUAL, 1000000);
        qemu_mutex_lock(&s->lock);
        rc = riscv_error_injection_tick(record);
    }
    qemu_mutex_unlock(&s->lock);

    if (rc == RISCV_RERI_INJECT_LOW || rc == RISCV_RERI_INJECT_HIGH) {
        qemu_irq_raise(s->irqs[RISCV_RERI_DRAM_IRQ_LOW_PRIORITY]);
    }
}

static const MemoryRegionOps riscv_reri_dram_dev_ops = {
    .read_with_attrs = riscv_reri_dram_dev_read_impl,
    .write_with_attrs = riscv_reri_dram_dev_write_impl,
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

static void riscv_reri_dram_dev_realize(DeviceState *dev, Error **errp)
{
    RiscvReriDramDev *s = RISCV_RERI_DRAM_DEV(dev);

    qdev_init_gpio_out(dev, s->irqs, RISCV_RERI_DRAM_DEV_IRQS);

    memset(&s->err_bank, 0, sizeof(s->err_bank));
    riscv_reri_register_init(&s->err_bank, RERI_DRAM_VENDOR_ID,
                             RERI_DRAM_IMP_ID, RERI_DRAM_NR_RECORDS);

    memory_region_init_io(&s->iomem, OBJECT(dev), &riscv_reri_dram_dev_ops,
                          s, TYPE_RISCV_RERI_DRAM_DEV,
                          RISCV_RERI_DRAM_DEV_SIZE);
    sysbus_init_mmio(SYS_BUS_DEVICE(dev), &s->iomem);
    sysbus_init_irq(SYS_BUS_DEVICE(dev),
                    &s->irqs[RISCV_RERI_DRAM_IRQ_LOW_PRIORITY]);

    s->co = qemu_coroutine_create(riscv_reri_dram_error_inject, s);
    qemu_mutex_init(&s->lock);
}

static void riscv_reri_dram_dev_reset(Object *obj, ResetType type)
{
    RiscvReriDramDev *s = RISCV_RERI_DRAM_DEV(obj);

    memset(&s->err_bank.records[0], 0, sizeof(s->err_bank.records[0]));
}

static void riscv_reri_dram_dev_class_init(ObjectClass *klass,
                                             const void *data)
{
    DeviceClass *dc = DEVICE_CLASS(klass);
    ResettableClass *rc = RESETTABLE_CLASS(klass);

    dc->realize = riscv_reri_dram_dev_realize;
    rc->phases.enter = riscv_reri_dram_dev_reset;
}

static const TypeInfo riscv_reri_dram_dev_info = {
    .name = TYPE_RISCV_RERI_DRAM_DEV,
    .parent = TYPE_SYS_BUS_DEVICE,
    .instance_size = sizeof(RiscvReriDramDev),
    .class_init = riscv_reri_dram_dev_class_init,
};

DeviceState *riscv_reri_dram_dev_create(hwaddr addr)
{
    DeviceState *dev = qdev_new(TYPE_RISCV_RERI_DRAM_DEV);

    assert(!(addr & 0x3));

    sysbus_realize_and_unref(SYS_BUS_DEVICE(dev), &error_fatal);
    sysbus_mmio_map(SYS_BUS_DEVICE(dev), 0, addr);

    return dev;
}

static void riscv_dram_dev_register_types(void)
{
    type_register_static(&riscv_reri_dram_dev_info);
}

type_init(riscv_dram_dev_register_types);
