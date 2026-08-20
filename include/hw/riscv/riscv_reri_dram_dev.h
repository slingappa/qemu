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

#ifndef __RISCV_RERI_DRAM_DEV_H
#define __RISCV_RERI_DRAM_DEV_H

#include "qom/object.h"
#include "hw/misc/dram_error.h"
#include "hw/riscv/riscv_reri_helper.h"

#define TYPE_RISCV_RERI_DRAM_DEV "riscv.reri.dram"

#define RISCV_RERI_DRAM_DEV(obj) \
    OBJECT_CHECK(RiscvReriDramDev, (obj), \
    TYPE_RISCV_RERI_DRAM_DEV)

#define RISCV_RERI_DRAM_DEV_IRQS  2
#define RISCV_RERI_DRAM_DEV_SIZE  4096

typedef struct RiscvReriDramDev {
    /*< private >*/
    SysBusDevice parent_obj;

    /*< public >*/
    qemu_irq irqs[RISCV_RERI_DRAM_DEV_IRQS];
    Coroutine *co;
    QemuCoSleep w;
    QemuMutex lock;
    MemoryRegion iomem;
    RiscvReriErrorBank err_bank;
} RiscvReriDramDev;

enum {
    RISCV_RERI_DRAM_IRQ_LOW_PRIORITY = 0,
    RISCV_RERI_DRAM_IRQ_HIGH_PRIORITY = 1
};

DeviceState *riscv_reri_dram_dev_create(hwaddr addr);
int riscv_reri_dram_dev_inject(void *opaque, const DRAMError *dram_err);

#endif
