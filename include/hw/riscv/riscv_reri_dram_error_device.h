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

#ifndef __RISCV_RERI_DRAM_ERROR_DEVICE_H
#define __RISCV_RERI_DRAM_ERROR_DEVICE_H

#include "qom/object.h"
#include "hw/misc/dram_error.h"
#include "hw/riscv/riscv_reri_helper.h"

#define TYPE_RISCV_RERI_DRAM_ERROR_DEVICE "riscv.reri.dram-error"

#define RISCV_RERI_DRAM_ERROR_DEVICE(obj) \
    OBJECT_CHECK(RiscvReriDramErrorDevice, (obj), \
    TYPE_RISCV_RERI_DRAM_ERROR_DEVICE)

#define RISCV_RERI_DRAM_ERROR_IRQS      2
#define RISCV_RERI_DRAM_ERROR_DEV_SIZE  4096

typedef struct RiscvReriDramErrorDevice {
    /*< private >*/
    SysBusDevice parent_obj;

    /*< public >*/
    qemu_irq irqs[RISCV_RERI_DRAM_ERROR_IRQS];
    Coroutine *co;
    QemuCoSleep w;
    QemuMutex lock;
    MemoryRegion iomem;
    RiscvReriErrorBank err_bank;
} RiscvReriDramErrorDevice;

enum {
    RISCV_RERI_DRAM_IRQ_LOW_PRIORITY = 0,
    RISCV_RERI_DRAM_IRQ_HIGH_PRIORITY = 1
};

DeviceState *riscv_reri_dram_error_device_create(hwaddr addr);
int riscv_reri_dram_error_device_inject(void *opaque, const DRAMError *dram_err);

#endif
