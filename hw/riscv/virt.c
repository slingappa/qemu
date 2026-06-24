/*
 * QEMU RISC-V VirtIO Board
 *
 * Copyright (c) 2017 SiFive, Inc.
 *
 * RISC-V machine with 16550a UART and VirtIO MMIO
 *
 * This program is free software; you can redistribute it and/or modify it
 * under the terms and conditions of the GNU General Public License,
 * version 2 or later, as published by the Free Software Foundation.
 *
 * This program is distributed in the hope it will be useful, but WITHOUT
 * ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or
 * FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License for
 * more details.
 *
 * You should have received a copy of the GNU General Public License along with
 * this program.  If not, see <http://www.gnu.org/licenses/>.
 */

#include "qemu/osdep.h"
#include "qemu/units.h"
#include "qemu/error-report.h"
#include "qemu/guest-random.h"
#include "qemu/target-info.h"
#include "qapi/error.h"
#include "hw/core/boards.h"
#include "hw/core/loader.h"
#include "hw/core/sysbus.h"
#include "hw/core/qdev-properties.h"
#include "hw/char/serial-mm.h"
#include "target/riscv/cpu.h"
#include "hw/core/sysbus-fdt.h"
#include "hw/riscv/riscv_hart.h"
#include "hw/riscv/iommu.h"
#include "hw/riscv/riscv-iommu.h"
#include "hw/riscv/riscv-iommu-bits.h"
#include "hw/riscv/virt.h"
#include "hw/riscv/boot.h"
#include "hw/riscv/device-common.h"
#include "hw/riscv/fdt-common.h"
#include "hw/riscv/numa.h"
#include "kvm/kvm_riscv.h"
#include "hw/firmware/smbios.h"
#include "hw/intc/riscv_aclint.h"
#include "hw/intc/riscv_aplic.h"
#include "hw/intc/sifive_plic.h"
#include "hw/misc/sifive_test.h"
#include "hw/misc/riscv_rpmi.h"
#include "hw/riscv/rpmi-fdt.h"
#include "hw/core/platform-bus.h"
#include "chardev/char.h"
#include "system/device_tree.h"
#include "system/system.h"
#include "system/runstate.h"
#include "system/tcg.h"
#include "system/kvm.h"
#include "system/tpm.h"
#include "system/qtest.h"
#include "system/blockdev.h"
#include "hw/pci/pci.h"
#include "hw/pci-host/gpex.h"
#include "hw/display/ramfb.h"
#include "hw/acpi/aml-build.h"
#include "qapi/qapi-type-infos-common.h"
#include "hw/virtio/virtio-iommu.h"
#include "hw/uefi/var-service-api.h"
#include "qemu/log.h"
#include "hw/riscv/riscv_reri_hart_dev.h"
#include "hw/riscv/trace-encoder.h"
#include "hw/riscv/trace-ram-sink.h"
#include "hw/riscv/riscv_reri_dram_dev.h"
#include "hw/riscv/riscv_reri_hart_dev.h"

#include "aia.h"

/* KVM AIA only supports APLIC MSI. APLIC Wired is always emulated by QEMU. */
static bool virt_use_kvm_aia_aplic_imsic(RISCVVirtAIAType aia_type)
{
    bool msimode = aia_type == VIRT_AIA_TYPE_APLIC_IMSIC;

    return riscv_is_kvm_aia_aplic_imsic(msimode);
}

static bool virt_get_reri(Object *obj, Error **errp)
{
    RISCVVirtState *s = RISCV_VIRT_MACHINE(obj);

    return s->have_reri;
}

static void virt_set_reri(Object *obj, bool value, Error **errp)
{
    RISCVVirtState *s = RISCV_VIRT_MACHINE(obj);

    s->have_reri = value;
}

static bool virt_get_trace_log(Object *obj, Error **errp)
{
    RISCVVirtState *s = RISCV_VIRT_MACHINE(obj);

    return s->trace_log;
}

static void virt_set_trace_log(Object *obj, bool value, Error **errp)
{
    RISCVVirtState *s = RISCV_VIRT_MACHINE(obj);

    s->trace_log = value;
}

static bool virt_get_trace_dryrun(Object *obj, Error **errp)
{
    RISCVVirtState *s = RISCV_VIRT_MACHINE(obj);

    return s->trace_dryrun;
}

static void virt_set_trace_dryrun(Object *obj, bool value, Error **errp)
{
    RISCVVirtState *s = RISCV_VIRT_MACHINE(obj);

    s->trace_dryrun = value;
}

static bool virt_is_acpi_enabled(RISCVVirtState *s)
{
    return s->acpi != ON_OFF_AUTO_OFF;
}

static bool virt_use_emulated_aplic(RISCVVirtAIAType aia_type)
{
    bool msimode = aia_type == VIRT_AIA_TYPE_APLIC_IMSIC;

    return riscv_use_emulated_aplic(msimode);
}

static bool virt_aclint_allowed(void)
{
    return tcg_enabled() || qtest_enabled();
}

#define TR_DEV_REGMAP_SIZE 0x1000
/* For VIRT_CPUS_MAX = 512: TRACE_DEV_REG_MAX = 0x200000 */
#define TRACE_DEV_REG_MAX (TR_DEV_REGMAP_SIZE * VIRT_CPUS_MAX)

/*
 * 64k for the RAM Sink that includes the 4k (0x1000)
 * for regs, for each possible CPU. For 512 max CPUs,
 * total size = 0x2000000.
 */
#define TRACE_RAM_SINK_SIZE (1UL << 16)

static const MemMapEntry virt_memmap[] = {
    [VIRT_DEBUG] =        {        0x0,         0x100 },
    [VIRT_MROM] =         {     0x1000,        0xf000 },
    [VIRT_TEST] =         {   0x100000,        0x1000 },
    [VIRT_RTC] =          {   0x101000,        0x1000 },
    [VIRT_CLINT] =        {  0x2000000,       0x10000 },
    [VIRT_ACLINT_SSWI] =  {  0x2F00000,        0x4000 },
    [VIRT_PCIE_PIO] =     {  0x3000000,       0x10000 },
    [VIRT_IOMMU_SYS] =    {  0x3010000,        0x1000 },
    [VIRT_RERI_BANK_DRAM] =  {  0x4000000,    0x10000 },
    [VIRT_RERI_BANK_HARTS] = {  0x4010000,    HARTS_ERR_BANK_SIZE(VIRT_CPUS_MAX) },
    [VIRT_TR_ENCODERS] =  {  0x3020000, TRACE_DEV_REG_MAX },
    [VIRT_PLATFORM_BUS] = {  0x5000000,     0x2000000 },
    [VIRT_TR_RAM_SINKS] = {  0x6000000, TRACE_RAM_SINK_SIZE * VIRT_CPUS_MAX },
    [VIRT_PLIC] =         {  0xc000000, VIRT_PLIC_SIZE(VIRT_CPUS_MAX * 2) },
    [VIRT_APLIC_M] =      {  0xc000000, APLIC_SIZE(VIRT_CPUS_MAX) },
    [VIRT_APLIC_S] =      {  0xd000000, APLIC_SIZE(VIRT_CPUS_MAX) },
    [VIRT_UART0] =        { 0x10000000,         0x100 },
    [VIRT_VIRTIO] =       { 0x10001000,        0x1000 },
    /* UART1 supports page isolation from UART0 */
    [VIRT_UART1] =        { 0x1000a000,         0x100 },
    [VIRT_FW_CFG] =       { 0x10100000,          0x18 },
    [VIRT_RPMI_SHMEM] =   { 0x10200000,       0x20000 },
    [VIRT_RPMI_DOORBELL] = { 0x10230000,        0x1000 },
    [VIRT_RPMI_CPPC_FASTCHAN] = { 0x10240000,   0x4000 },
    [VIRT_FLASH] =        { 0x20000000,     0x4000000 },
    [VIRT_IMSIC_M] =      { 0x24000000, VIRT_IMSIC_MAX_SIZE },
    [VIRT_IMSIC_S] =      { 0x28000000, VIRT_IMSIC_MAX_SIZE },
    [VIRT_PCIE_ECAM] =    { 0x30000000,    0x10000000 },
    [VIRT_PCIE_MMIO] =    { 0x40000000,    0x40000000 },
    [VIRT_DRAM] =         { 0x80000000,           0x0 },
};

#define VIRT_RPMI_A2P_REQ_SIZE \
    ((virt_memmap[VIRT_RPMI_SHMEM].size - 0x2000) / 4)
#define VIRT_RPMI_P2A_REQ_SIZE 0

/* PCIe high mmio is fixed for RV32 */
#define VIRT32_HIGH_PCIE_MMIO_BASE  0x300000000ULL
#define VIRT32_HIGH_PCIE_MMIO_SIZE  (4 * GiB)

/* PCIe high mmio for RV64, size is fixed but base depends on top of RAM */
#define VIRT64_HIGH_PCIE_MMIO_SIZE  (16 * GiB)

static MemMapEntry virt_high_pcie_memmap;

#define VIRT_FLASH_SECTOR_SIZE (256 * KiB)
#define VIRT_RPMI_MM_PFLASH_STORE_SIZE (1 * MiB)

static void virt_flash_create(RISCVVirtState *s)
{
    s->flash[0] = riscv_flash_create(OBJECT(s), "virt.flash0", "pflash0",
                                     VIRT_FLASH_SECTOR_SIZE);
    s->flash[1] = riscv_flash_create(OBJECT(s), "virt.flash1", "pflash1",
                                     VIRT_FLASH_SECTOR_SIZE);
}

static void virt_flash_map(RISCVVirtState *s,
                           MemoryRegion *sysmem)
{
    hwaddr flashsize = s->memmap[VIRT_FLASH].size / 2;
    hwaddr flashbase = s->memmap[VIRT_FLASH].base;

    riscv_init_flash_map(s->flash[0], flashbase, flashsize,
                         sysmem, VIRT_FLASH_SECTOR_SIZE);
    riscv_init_flash_map(s->flash[1], flashbase + flashsize, flashsize,
                         sysmem, VIRT_FLASH_SECTOR_SIZE);
}

static void create_fdt_socket_plic(RISCVVirtState *s,
                                   int socket,
                                   uint32_t *phandle, uint32_t *intc_phandles,
                                   uint32_t *plic_phandles)
{
    int cpu;
    g_autofree char *plic_name = NULL;
    g_autofree uint32_t *plic_cells;
    MachineState *ms = MACHINE(s);
    unsigned long plic_addr = s->memmap[VIRT_PLIC].base +
                              (s->memmap[VIRT_PLIC].size * socket);
    bool numa_enabled = riscv_numa_enabled(MACHINE(s));
    uint32_t cells_length;

    plic_name = g_strdup_printf("/soc/interrupt-controller@%lx", plic_addr);

    if (kvm_enabled()) {
        cells_length = s->soc[socket].num_harts * 2;
        plic_cells = g_new0(uint32_t, cells_length);

        for (cpu = 0; cpu < s->soc[socket].num_harts; cpu++) {
            plic_cells[cpu * 2 + 0] = cpu_to_be32(intc_phandles[cpu]);
            plic_cells[cpu * 2 + 1] = cpu_to_be32(IRQ_S_EXT);
        }
   } else {
        cells_length = s->soc[socket].num_harts * 4;
        plic_cells = g_new0(uint32_t, cells_length);

        for (cpu = 0; cpu < s->soc[socket].num_harts; cpu++) {
            plic_cells[cpu * 4 + 0] = cpu_to_be32(intc_phandles[cpu]);
            plic_cells[cpu * 4 + 1] = cpu_to_be32(IRQ_M_EXT);
            plic_cells[cpu * 4 + 2] = cpu_to_be32(intc_phandles[cpu]);
            plic_cells[cpu * 4 + 3] = cpu_to_be32(IRQ_S_EXT);
        }
    }

    plic_phandles[socket] = (*phandle)++;

    riscv_create_fdt_plic(ms->fdt, plic_addr, s->memmap[VIRT_PLIC].size,
                          plic_phandles[socket], FDT_PLIC_INT_CELLS,
                          FDT_PLIC_ADDR_CELLS, plic_cells,
                          cells_length * sizeof(uint32_t),
                          VIRT_IRQCHIP_NUM_SOURCES - 1,
                          numa_enabled, socket);

    if (!socket) {
        platform_bus_add_all_fdt_nodes(ms->fdt, plic_name,
                                       s->memmap[VIRT_PLATFORM_BUS].base,
                                       s->memmap[VIRT_PLATFORM_BUS].size,
                                       VIRT_PLATFORM_BUS_IRQ);
    }
}

static void create_fdt_pmu(RISCVVirtState *s)
{
    g_autofree char *pmu_name = g_strdup_printf("/pmu");
    MachineState *ms = MACHINE(s);
    RISCVCPU *hart = &s->soc[0].harts[0];

    qemu_fdt_add_subnode(ms->fdt, pmu_name);
    qemu_fdt_setprop_string(ms->fdt, pmu_name, "compatible", "riscv,pmu");
    riscv_pmu_generate_fdt_node(ms->fdt, hart->pmu_avail_ctrs, pmu_name);
}

static void create_fdt_sockets(RISCVVirtState *s,
                               uint32_t *phandle,
                               uint32_t *irq_mmio_phandle,
                               uint32_t *irq_pcie_phandle,
                               uint32_t *irq_virtio_phandle,
                               uint32_t *msi_pcie_phandle)
{
    int socket, phandle_pos;
    MachineState *ms = MACHINE(s);
    uint32_t msi_m_phandle = 0, msi_s_phandle = 0;
    uint32_t xplic_phandles[MAX_NODES];
    g_autofree uint32_t *intc_phandles = NULL;
    int socket_count = riscv_socket_count(ms);
    bool numa_enabled = riscv_numa_enabled(ms);
    bool is_32_bit = riscv_is_32bit(&s->soc[0]);
    APLICFdtProps aplic_props;
    ACLINTFdtProps aclint_props;

    riscv_fdt_create_cpu_socket_subnode(ms->fdt,
        kvm_enabled() ? kvm_riscv_get_timebase_frequency(&s->soc->harts[0]) :
                        RISCV_ACLINT_DEFAULT_TIMEBASE_FREQ);

    intc_phandles = g_new0(uint32_t, ms->smp.cpus);

    if (virt_aclint_allowed() && s->have_aclint) {
        aclint_props.clint = &s->memmap[VIRT_CLINT];
        aclint_props.aclint_sswi = &s->memmap[VIRT_ACLINT_SSWI];
        aclint_props.aia_type = s->aia_type;
        aclint_props.numa_enabled = numa_enabled;
    }

    phandle_pos = ms->smp.cpus;
    for (socket = (socket_count - 1); socket >= 0; socket--) {
        hwaddr memaddr = s->memmap[VIRT_DRAM].base +
                         riscv_socket_mem_offset(ms, socket);
        uint64_t memsize = riscv_socket_mem_size(ms, socket);

        phandle_pos -= s->soc[socket].num_harts;

        riscv_create_fdt_socket_cpus(ms->fdt, (&s->soc[socket])->harts, socket,
                                     s->soc[socket].num_harts,
                                     s->soc[socket].hartid_base,
                                     phandle, &intc_phandles[phandle_pos],
                                     numa_enabled, is_32_bit);

        riscv_create_fdt_socket_memory(ms->fdt, memaddr, memsize,
                                       socket, riscv_numa_enabled(ms));

        if (virt_aclint_allowed() && s->have_aclint) {
            aclint_props.socket = socket;
            aclint_props.num_harts = s->soc[socket].num_harts;
            riscv_create_fdt_socket_aclint(ms->fdt, &aclint_props,
                                           &intc_phandles[phandle_pos]);
        } else if (tcg_enabled()) {
            hwaddr clintaddr = s->memmap[VIRT_CLINT].base +
                               s->memmap[VIRT_CLINT].size * socket;

            riscv_create_fdt_socket_clint(ms->fdt, clintaddr,
                                          s->memmap[VIRT_CLINT].size,
                                          socket, &intc_phandles[phandle_pos],
                                          s->soc[socket].num_harts,
                                          numa_enabled);
        }
    }

    if (s->aia_type == VIRT_AIA_TYPE_APLIC_IMSIC) {
        IMSICFdtProps props = {
            .soc = &s->soc,
            .socket_count = riscv_socket_count(ms),
            .smp_cpus = ms->smp.cpus,
            .imsic_m_base = !kvm_enabled() ? s->memmap[VIRT_IMSIC_M].base : 0,
            .imsic_s_base = s->memmap[VIRT_IMSIC_S].base,
            .imsic_group_max_size = VIRT_IMSIC_GROUP_MAX_SIZE,
            .irqchip_num_msis = VIRT_IRQCHIP_NUM_MSIS,
            .aia_guests = s->aia_guests
        };

        riscv_create_fdt_imsic(ms->fdt, &props, phandle, intc_phandles,
                               &msi_m_phandle, &msi_s_phandle);

        *msi_pcie_phandle = msi_s_phandle;
    }

    if (s->aia_type != VIRT_AIA_TYPE_NONE) {
        aplic_props.aplic_m = !kvm_enabled() ? &s->memmap[VIRT_APLIC_M] : NULL;
        aplic_props.aplic_s = &s->memmap[VIRT_APLIC_S];
        aplic_props.socket = 0;
        aplic_props.num_harts = ms->smp.cpus;
        aplic_props.numa_enabled = numa_enabled;
        aplic_props.irqchip_num_sources = VIRT_IRQCHIP_NUM_SOURCES;
        aplic_props.aia_type = s->aia_type;
    }

    /*
     * With KVM AIA aplic-imsic, using an irqchip without split
     * mode, we'll use only one APLIC instance.
     */
    if (!virt_use_emulated_aplic(s->aia_type)) {
        riscv_create_fdt_socket_aplic(ms->fdt, &aplic_props,
                                      msi_m_phandle, msi_s_phandle, phandle,
                                      &intc_phandles[0], xplic_phandles);

        *irq_mmio_phandle = xplic_phandles[0];
        *irq_virtio_phandle = xplic_phandles[0];
        *irq_pcie_phandle = xplic_phandles[0];
    } else {
        phandle_pos = ms->smp.cpus;
        for (socket = (socket_count - 1); socket >= 0; socket--) {
            phandle_pos -= s->soc[socket].num_harts;

            if (s->aia_type == VIRT_AIA_TYPE_NONE) {
                create_fdt_socket_plic(s, socket, phandle,
                                       &intc_phandles[phandle_pos],
                                       xplic_phandles);
            } else {
                aplic_props.socket = socket;
                aplic_props.num_harts = s->soc[socket].num_harts;
                riscv_create_fdt_socket_aplic(ms->fdt, &aplic_props,
                                              msi_m_phandle, msi_s_phandle,
                                              phandle,
                                              &intc_phandles[phandle_pos],
                                              xplic_phandles);
            }
        }

        for (socket = 0; socket < socket_count; socket++) {
            if (socket == 0) {
                *irq_mmio_phandle = xplic_phandles[socket];
                *irq_virtio_phandle = xplic_phandles[socket];
                *irq_pcie_phandle = xplic_phandles[socket];
            }
            if (socket == 1) {
                *irq_virtio_phandle = xplic_phandles[socket];
                *irq_pcie_phandle = xplic_phandles[socket];
            }
            if (socket == 2) {
                *irq_pcie_phandle = xplic_phandles[socket];
            }
        }
    }

    if (s->aia_type != VIRT_AIA_TYPE_NONE) {
        g_autofree char *aplic_name =
            riscv_fdt_get_aplic_nodename(s->memmap[VIRT_APLIC_S].base);
        platform_bus_add_all_fdt_nodes(ms->fdt, aplic_name,
                                       s->memmap[VIRT_PLATFORM_BUS].base,
                                       s->memmap[VIRT_PLATFORM_BUS].size,
                                       VIRT_PLATFORM_BUS_IRQ);
    }

    riscv_socket_fdt_write_distance_matrix(ms);
}

static void create_fdt_virtio(RISCVVirtState *s, uint32_t irq_virtio_phandle)
{
    int i;
    MachineState *ms = MACHINE(s);
    hwaddr virtio_base = s->memmap[VIRT_VIRTIO].base;

    for (i = 0; i < VIRTIO_COUNT; i++) {
        g_autofree char *name = NULL;
        uint64_t size = s->memmap[VIRT_VIRTIO].size;
        hwaddr addr = virtio_base + i * size;

        name = g_strdup_printf("/soc/virtio_mmio@%"HWADDR_PRIx, addr);

        qemu_fdt_add_subnode(ms->fdt, name);
        qemu_fdt_setprop_string(ms->fdt, name, "compatible", "virtio,mmio");
        qemu_fdt_setprop_sized_cells(ms->fdt, name, "reg", 2, addr, 2, size);
        qemu_fdt_setprop_cell(ms->fdt, name, "interrupt-parent",
            irq_virtio_phandle);
        if (s->aia_type == VIRT_AIA_TYPE_NONE) {
            qemu_fdt_setprop_cell(ms->fdt, name, "interrupts",
                                  VIRTIO_IRQ + i);
        } else {
            qemu_fdt_setprop_cells(ms->fdt, name, "interrupts",
                                   VIRTIO_IRQ + i, 0x4);
        }
    }
}

static void create_fdt_uarts(RISCVVirtState *s, uint32_t irq_mmio_phandle)
{
    g_autofree char *name = NULL;
    MachineState *ms = MACHINE(s);

    if (s->uart1_present) {
        riscv_create_fdt_uart(ms->fdt, &s->memmap[VIRT_UART1],
                              UART1_IRQ, s->aia_type, irq_mmio_phandle);
    }

    riscv_create_fdt_uart(ms->fdt, &s->memmap[VIRT_UART0], UART0_IRQ,
                          s->aia_type, irq_mmio_phandle);

    name = riscv_fdt_get_uart_nodename(s->memmap[VIRT_UART0].base);
    qemu_fdt_setprop_string(ms->fdt, "/chosen", "stdout-path", name);
    qemu_fdt_setprop_string(ms->fdt, "/aliases", "serial0", name);
}

static void create_fdt_fw_cfg(RISCVVirtState *s)
{
    MachineState *ms = MACHINE(s);
    hwaddr base = s->memmap[VIRT_FW_CFG].base;
    hwaddr size = s->memmap[VIRT_FW_CFG].size;
    g_autofree char *nodename = g_strdup_printf("/fw-cfg@%" PRIx64, base);

    qemu_fdt_add_subnode(ms->fdt, nodename);
    qemu_fdt_setprop_string(ms->fdt, nodename,
                            "compatible", "qemu,fw-cfg-mmio");
    qemu_fdt_setprop_sized_cells(ms->fdt, nodename, "reg",
                                 2, base, 2, size);
    qemu_fdt_setprop(ms->fdt, nodename, "dma-coherent", NULL, 0);
}

static void create_fdt_virtio_iommu(RISCVVirtState *s, uint16_t bdf)
{
    const char compat[] = "virtio,pci-iommu\0pci1af4,1057";
    void *fdt = MACHINE(s)->fdt;
    uint32_t iommu_phandle;
    g_autofree char *iommu_node = NULL;
    g_autofree char *pci_node = NULL;

    pci_node = g_strdup_printf("/soc/pci@%"HWADDR_PRIx,
                               s->memmap[VIRT_PCIE_ECAM].base);
    iommu_node = g_strdup_printf("%s/virtio_iommu@%x,%x", pci_node,
                                 PCI_SLOT(bdf), PCI_FUNC(bdf));
    iommu_phandle = qemu_fdt_alloc_phandle(fdt);

    qemu_fdt_add_subnode(fdt, iommu_node);

    qemu_fdt_setprop(fdt, iommu_node, "compatible", compat, sizeof(compat));
    qemu_fdt_setprop_sized_cells(fdt, iommu_node, "reg",
                                 1, bdf << 8, 1, 0, 1, 0,
                                 1, 0, 1, 0);
    qemu_fdt_setprop_cell(fdt, iommu_node, "#iommu-cells", 1);
    qemu_fdt_setprop_cell(fdt, iommu_node, "phandle", iommu_phandle);

    qemu_fdt_setprop_cells(fdt, pci_node, "iommu-map",
                           0, iommu_phandle, 0, bdf,
                           bdf + 1, iommu_phandle, bdf + 1, 0xffff - bdf);
}

#define LOCAL_SSE_RAS_EVT               0x0
#define LOCAL_SSE_RAS_PLAT_EVT_START    0x4000
#define LOCAL_SSE_RAS_PLAT_EVT_END      0x7fff
#define GLOBAL_SSE_RAS_EVT              0x8000
#define GLOBAL_SSE_RAS_PLAT_EVT_START   0xc000
#define GLOBAL_SSE_RAS_PLAT_EVT_END     0xffff

static void create_fdt_reri_harts(RISCVVirtState *s, const MemMapEntry *memmap,
                                  uint32_t svec, uint32_t *sid)
{
    MachineState *ms = MACHINE(s);
    g_autofree uint32_t *cpu_fdt_phandles = g_new0(uint32_t, ms->smp.cpus);
    char *name;
    uint32_t src_id;
    int socket_count = riscv_socket_count(ms);
    int i;

    for (int socket = (socket_count - 1); socket >= 0; socket--) {
        for (i = 0; i < ms->smp.cpus; i++) {
            g_autofree char *cpu_name = g_strdup_printf("/cpus/cpu@%d",
                                            s->soc[socket].hartid_base + i);
            cpu_fdt_phandles[i] = cpu_to_be32(
                    qemu_fdt_get_phandle(ms->fdt, cpu_name));
        }
    }

    name = g_strdup_printf("/chosen/opensbi-config/ras-agent-0/harts@%lx",
                           (long)memmap[VIRT_RERI_BANK_HARTS].base);
    qemu_fdt_add_subnode(ms->fdt, name);
    qemu_fdt_setprop_string(ms->fdt, name, "compatible", "riscv,reri-harts");
    qemu_fdt_setprop_sized_cells(ms->fdt, name, "reg",
        2, memmap[VIRT_RERI_BANK_HARTS].base, 2, memmap[VIRT_RERI_BANK_HARTS].size);

    src_id = ++(*sid);
    *sid += ms->smp.cpus;
    qemu_fdt_setprop_cell(ms->fdt, name, "sse-event-id", svec);
    qemu_fdt_setprop(ms->fdt, name, "target-harts",
                     cpu_fdt_phandles, sizeof(*cpu_fdt_phandles) * ms->smp.cpus);
    qemu_fdt_setprop_cell(ms->fdt, name, "base-source-id", src_id);
    qemu_fdt_setprop_cell(ms->fdt, name, "notif-type", 1);

    g_free(name);
}

static void create_fdt_reri_dram(RISCVVirtState *s, const MemMapEntry *memmap,
                                 uint32_t svec, uint32_t *sid)
{
    char *name;
    MachineState *mc = MACHINE(s);
    uint32_t src_id;

    name = g_strdup_printf("/chosen/opensbi-config/ras-agent-0/dram@%lx",
                           (long)memmap[VIRT_RERI_BANK_DRAM].base);
    qemu_fdt_add_subnode(mc->fdt, name);
    qemu_fdt_setprop_string(mc->fdt, name, "compatible", "riscv,reri-dram");
    qemu_fdt_setprop_sized_cells(mc->fdt, name, "reg",
        2, memmap[VIRT_RERI_BANK_DRAM].base, 2, memmap[VIRT_RERI_BANK_DRAM].size);
    src_id = ++(*sid);
    qemu_fdt_setprop_cell(mc->fdt, name, "sse-event-id", svec);
    qemu_fdt_setprop_cell(mc->fdt, name, "source-id", src_id);
    qemu_fdt_setprop_cell(mc->fdt, name, "notif-type", 1);
    g_free(name);
}

static void create_fdt_apei_res_mem(RISCVVirtState *s, const MemMapEntry *memmap,
                                    uint64_t base, uint64_t size,
                                    uint32_t *phandle, uint32_t *res_mem_handle)
{
    char *name;
    MachineState *mc = MACHINE(s);

    *res_mem_handle = (*phandle)++;

    name = g_strdup_printf("/reserved-memory");
    qemu_fdt_add_subnode(mc->fdt, name);
    qemu_fdt_setprop_cell(mc->fdt, name, "#address-cells", 0x2);
    qemu_fdt_setprop_cell(mc->fdt, name, "#size-cells", 0x2);
    qemu_fdt_setprop(mc->fdt, name, "ranges", NULL, 0);
    g_free(name);

    name = g_strdup_printf("/reserved-memory/apei-ghes-reserved");
    qemu_fdt_add_subnode(mc->fdt, name);
    qemu_fdt_setprop_sized_cells(mc->fdt, name, "reg",
        2, base, 2, size);
    qemu_fdt_setprop_cells(mc->fdt, name, "phandle", *res_mem_handle);
    qemu_fdt_setprop(mc->fdt, name, "no-map", NULL, 0);

    g_free(name);
}

static void create_fdt_reri_base_node(RISCVVirtState *s, uint32_t rm_handle)
{
    MachineState *ms = MACHINE(s);
    char *name;

    name = g_strdup_printf("/chosen/%s", "opensbi-config");
    qemu_fdt_add_subnode(ms->fdt, name);
    qemu_fdt_setprop_string(ms->fdt, name, "compatible", "opensbi,config");
    g_free(name);

    name = g_strdup_printf("/chosen/opensbi-config/%s", "ras-agent-0");
    qemu_fdt_add_subnode(ms->fdt, name);
    qemu_fdt_setprop_string(ms->fdt, name, "compatible", "riscv,sbi-ras-agent");
    qemu_fdt_setprop_cell(ms->fdt, name, "reserved-memory-handle", rm_handle);
    qemu_fdt_setprop_cell(ms->fdt, name, "riscv,sbi-mpxy-channel-id", 0x1002);
    qemu_fdt_setprop_cell(ms->fdt, name, "#size-cells", 0x2);

    g_free(name);
}

#define APEI_MEM_SZ			0x80000UL

static void create_reri_nodes(RISCVVirtState *s, uint32_t *phandle)
{
    MachineState *ms = MACHINE(s);
    uint32_t reri_res_mem_phandle = 0, src_ids = 0;
    uint64_t ghes_mem_addr;

    ghes_mem_addr = riscv_compute_apei_addr(virt_memmap[VIRT_DRAM].base,
                                            virt_memmap[VIRT_DRAM].size,
                                            0, /* at the end of DRAM */
                                            APEI_MEM_SZ, ms);

    create_fdt_apei_res_mem(s, virt_memmap, ghes_mem_addr, APEI_MEM_SZ, phandle,
                            &reri_res_mem_phandle);
    create_fdt_reri_base_node(s, reri_res_mem_phandle);
    create_fdt_reri_harts(s, virt_memmap, LOCAL_SSE_RAS_EVT, &src_ids);
    create_fdt_reri_dram(s, virt_memmap, GLOBAL_SSE_RAS_EVT, &src_ids);
    RERI_DEBUG("APEI memory address: 0x%lx\n", ghes_mem_addr);
    RERI_DEBUG("APEI reserved memory created, phandle: 0x%x\n", reri_res_mem_phandle);

    create_fdt_reri_base_node(s, reri_res_mem_phandle);
    create_fdt_reri_harts(s, virt_memmap, LOCAL_SSE_RAS_EVT, &src_ids);

    create_fdt_reri_dram(s, virt_memmap, GLOBAL_SSE_RAS_EVT, &src_ids);
}

static void create_fdt_rvtrace(RISCVVirtState *s)
{
    static const char * const tr_compat[2] = { "qemu,trace-component",
                                               "riscv,trace-component" };
    g_autofree char *cpu_name = NULL, *ram_sink_name = NULL,
                    *trencoder_name = NULL, *ep = NULL;
    MachineState *ms = MACHINE(s);
    int socket_count = riscv_socket_count(ms), i;
    uint64_t addr, size = 0x100;
    uint32_t rs_phandle;
    RISCVCPU *cpu_ptr;


    for (i = 0; i < socket_count; i++) {
        for (int cpu = 0; cpu < s->soc[i].num_harts; cpu++) {
            cpu_ptr = &s->soc[i].harts[cpu];
            if (!cpu_ptr->trencoder) {
                continue;
            }
            cpu_name = g_strdup_printf("/cpus/cpu@%d",
                                       s->soc[i].hartid_base + cpu);

            /* Ramsink device nodes */
            ram_sink_name = g_strdup_printf("/soc/ramsink@%d",
                                            s->soc[i].hartid_base + cpu);
            qemu_fdt_add_subnode(ms->fdt, ram_sink_name);
            addr = object_property_get_uint(cpu_ptr->trencoder, "dest-baseaddr",
                                            &error_abort);
            qemu_fdt_setprop_sized_cells(ms->fdt, ram_sink_name, "reg", 2, addr,
                                         2, size);
            qemu_fdt_setprop_string_array(ms->fdt, ram_sink_name, "compatible",
                                          (char **)&tr_compat,
                                          ARRAY_SIZE(tr_compat));
            qemu_fdt_setprop_phandle(ms->fdt, ram_sink_name, "cpus", cpu_name);
            ep = g_strdup_printf("%s/in-ports/port/endpoint", ram_sink_name);
            qemu_fdt_add_path(ms->fdt, ep);
            rs_phandle = qemu_fdt_alloc_phandle(ms->fdt);
            qemu_fdt_setprop_cell(ms->fdt, ep, "phandle", rs_phandle);

            /* Encoder device nodes */
            trencoder_name = g_strdup_printf("/soc/encoder@%d",
                                             s->soc[i].hartid_base + cpu);
            qemu_fdt_add_subnode(ms->fdt, trencoder_name);
            addr = object_property_get_uint(cpu_ptr->trencoder, "baseaddr",
                                            &error_abort);
            qemu_fdt_setprop_sized_cells(ms->fdt, trencoder_name, "reg", 2,
                                         addr, 2, size);
            qemu_fdt_setprop_string_array(ms->fdt, trencoder_name, "compatible",
                                          (char **)&tr_compat,
                                          ARRAY_SIZE(tr_compat));
            qemu_fdt_setprop_phandle(ms->fdt, trencoder_name, "cpus", cpu_name);
            ep = g_strdup_printf("%s/out-ports/port/endpoint", trencoder_name);
            qemu_fdt_add_path(ms->fdt, ep);
            qemu_fdt_setprop_cell(ms->fdt, ep, "remote-endpoint", rs_phandle);
        }
    }
}

static void create_fdt_iommu(RISCVVirtState *s, uint16_t bdf)
{
    const char comp[] = "riscv,pci-iommu";
    void *fdt = MACHINE(s)->fdt;
    uint32_t iommu_phandle;
    g_autofree char *iommu_node = NULL;
    g_autofree char *pci_node = NULL;

    pci_node = g_strdup_printf("/soc/pci@%"HWADDR_PRIx,
                               s->memmap[VIRT_PCIE_ECAM].base);
    iommu_node = g_strdup_printf("%s/iommu@%x", pci_node, bdf);
    iommu_phandle = qemu_fdt_alloc_phandle(fdt);
    qemu_fdt_add_subnode(fdt, iommu_node);

    qemu_fdt_setprop(fdt, iommu_node, "compatible", comp, sizeof(comp));
    qemu_fdt_setprop_cell(fdt, iommu_node, "#iommu-cells", 1);
    qemu_fdt_setprop_cell(fdt, iommu_node, "phandle", iommu_phandle);
    qemu_fdt_setprop_cells(fdt, iommu_node, "reg",
                           bdf << 8, 0, 0, 0, 0);
    qemu_fdt_setprop_cells(fdt, pci_node, "iommu-map",
                           0, iommu_phandle, 0, bdf,
                           bdf + 1, iommu_phandle, bdf + 1, 0xffff - bdf);
    s->pci_iommu_bdf = bdf;
}

#define VIRT_RPMI_CPPC_FASTCHAN_FEEDBACK_OFFSET 0x2000

static const RiscvRpmiCppcProfile virt_rpmi_cppc_profile = {
    .highest_perf = 32,
    .nominal_perf = 30,
    .lowest_nonlinear_perf = 8,
    .lowest_perf = 8,
    .reference_perf = 1,
    .lowest_freq = 800,
    .nominal_freq = 3000,
    .transition_latency = 0,
};

static const RiscvRpmiServiceConfig virt_rpmi_services[] = {
    {
        .node_name = "sysreset",
        .compatible = "riscv,rpmi-system-reset",
        .service_group = RPMI_SRVGRP_SYSTEM_RESET,
    },
    {
        .node_name = "hsm",
        .compatible = "riscv,rpmi-hsm",
        .service_group = RPMI_SRVGRP_HSM,
    },
    {
        .node_name = "suspend",
        .compatible = "riscv,rpmi-system-suspend",
        .service_group = RPMI_SRVGRP_SYSTEM_SUSPEND,
    },
    {
        .node_name = "cppc",
        .compatible = "riscv,rpmi-cppc",
        .service_group = RPMI_SRVGRP_CPPC,
    },
    {
        .node_name = "logging",
        .compatible = "riscv,rpmi-logging",
        .service_group = RPMI_SRVGRP_LOGGING,
    },
    {
        .node_name = "mm",
        .compatible = "riscv,rpmi-mpxy-mm",
        .service_group = RPMI_SRVGRP_MANAGEMENT_MODE,
        .has_mpxy_channel = true,
        .mpxy_channel = RISCV_RPMI_SBI_MPXY_MM_CHANNEL,
    },
    {
        .node_name = "clock",
        .compatible = "riscv,rpmi-mpxy-clock",
        .service_group = RPMI_SRVGRP_CLOCK,
        .has_mpxy_channel = true,
        .mpxy_channel = RISCV_RPMI_SBI_MPXY_CLOCK_CHANNEL,
    },
    {
        .node_name = "sysmsi",
        .compatible = "riscv,rpmi-mpxy-system-msi",
        .service_group = RPMI_SRVGRP_SYSTEM_MSI,
        .has_mpxy_channel = true,
        .mpxy_channel = RISCV_RPMI_SBI_MPXY_SYSMSI_CHANNEL,
    },
};

static uint32_t virt_rpmi_service_count(RISCVVirtState *s)
{
    return s->aia_type == VIRT_AIA_TYPE_APLIC_IMSIC ?
           ARRAY_SIZE(virt_rpmi_services) : ARRAY_SIZE(virt_rpmi_services) - 2;
}

static void virt_rpmi_system_reset(void)
{
    qemu_system_reset_request(SHUTDOWN_CAUSE_GUEST_RESET);
}

static void virt_rpmi_system_shutdown(void)
{
    qemu_system_shutdown_request(SHUTDOWN_CAUSE_GUEST_SHUTDOWN);
}

static const RiscvRpmiMachineOps virt_rpmi_machine_ops = {
    .system_reset = virt_rpmi_system_reset,
    .system_shutdown = virt_rpmi_system_shutdown,
};

static RiscvRpmiConfig virt_rpmi_config(RISCVVirtState *s,
                                        const uint32_t *hart_ids,
                                        uint32_t hart_count,
                                        BlockBackend *mm_store_blk)
{
    uint64_t mm_store_offset = 0;
    uint64_t mm_store_size = 0;

    if (mm_store_blk) {
        hwaddr flashsize = s->memmap[VIRT_FLASH].size / 2;

        assert(flashsize > VIRT_RPMI_MM_PFLASH_STORE_SIZE);
        mm_store_offset = flashsize - VIRT_RPMI_MM_PFLASH_STORE_SIZE;
        mm_store_size = VIRT_RPMI_MM_PFLASH_STORE_SIZE;
    }

    return (RiscvRpmiConfig) {
        .doorbell_base = s->memmap[VIRT_RPMI_DOORBELL].base,
        .shmem_base = s->memmap[VIRT_RPMI_SHMEM].base,
        .shmem_size = s->memmap[VIRT_RPMI_SHMEM].size,
        .a2p_req_size = VIRT_RPMI_A2P_REQ_SIZE,
        .p2a_req_size = VIRT_RPMI_P2A_REQ_SIZE,
        .platform_info = "QEMU RISC-V virt RPMI",
        .mm_store_blk = mm_store_blk,
        .mm_store_offset = mm_store_offset,
        .mm_store_size = mm_store_size,
        .machine_ops = &virt_rpmi_machine_ops,
        .hart_ids = hart_ids,
        .hart_count = hart_count,
        .sysmsi_msi_base = s->memmap[VIRT_IMSIC_S].base,
        .sysmsi_msi_size = s->memmap[VIRT_IMSIC_S].size,
        .cppc_fastchan_base = s->memmap[VIRT_RPMI_CPPC_FASTCHAN].base,
        .cppc_fastchan_size = s->memmap[VIRT_RPMI_CPPC_FASTCHAN].size,
        .cppc_perf_request_offset = 0,
        .cppc_perf_feedback_offset =
            VIRT_RPMI_CPPC_FASTCHAN_FEEDBACK_OFFSET,
        .cppc_profile = &virt_rpmi_cppc_profile,
        .services = virt_rpmi_services,
        .service_count = virt_rpmi_service_count(s),
    };
}

static void create_fdt_rpmi(RISCVVirtState *s, uint32_t *phandle,
                            uint32_t msi_phandle)
{
    uint32_t rpmi_mbox_handle;
    uint32_t mpxy_mbox_handle;
    uint32_t i;
    RiscvRpmiFdtMboxConfig cfg = {
        .shmem_base = s->memmap[VIRT_RPMI_SHMEM].base,
        .doorbell_base = s->memmap[VIRT_RPMI_DOORBELL].base,
        .a2p_req_size = VIRT_RPMI_A2P_REQ_SIZE,
        .p2a_req_size = VIRT_RPMI_P2A_REQ_SIZE,
        .doorbell_size = s->memmap[VIRT_RPMI_DOORBELL].size,
        .has_p2a_doorbell_sysmsi =
            s->aia_type == VIRT_AIA_TYPE_APLIC_IMSIC,
    };

    riscv_rpmi_fdt_add_mbox(MACHINE(s)->fdt, &cfg, phandle,
                            &rpmi_mbox_handle);

    if (s->aia_type == VIRT_AIA_TYPE_APLIC_IMSIC) {
        riscv_rpmi_fdt_add_sbi_mpxy_mbox(MACHINE(s)->fdt, phandle, true,
                                         msi_phandle, &mpxy_mbox_handle);
        riscv_rpmi_fdt_add_sbi_mpxy_sysmsi(MACHINE(s)->fdt, phandle,
                                           msi_phandle, mpxy_mbox_handle);
        riscv_rpmi_fdt_add_sbi_mpxy_clock(MACHINE(s)->fdt,
                                          mpxy_mbox_handle);
    }

    for (i = 0; i < virt_rpmi_service_count(s); i++) {
        riscv_rpmi_fdt_add_service_node(MACHINE(s)->fdt,
                                        &virt_rpmi_services[i],
                                        rpmi_mbox_handle);
    }
}

static void finalize_fdt(RISCVVirtState *s)
{
    uint32_t phandle = 1, irq_mmio_phandle = 1, msi_pcie_phandle = 1;
    uint32_t irq_pcie_phandle = 1, irq_virtio_phandle = 1;
    uint32_t iommu_sys_phandle = 1;

    create_fdt_sockets(s, &phandle, &irq_mmio_phandle,
                       &irq_pcie_phandle, &irq_virtio_phandle,
                       &msi_pcie_phandle);

    create_fdt_virtio(s, irq_virtio_phandle);

    if (virt_is_iommu_sys_enabled(s)) {
        iommu_sys_phandle =
            riscv_create_fdt_riscv_iommu_sys(MACHINE(s)->fdt,
                                             s->memmap[VIRT_IOMMU_SYS].base,
                                             s->memmap[VIRT_IOMMU_SYS].size,
                                             &phandle,
                                             irq_mmio_phandle,
                                             msi_pcie_phandle,
                                             IOMMU_SYS_IRQ);
    }

    riscv_create_fdt_pcie(MACHINE(s)->fdt, s->aia_type,
                          virt_is_iommu_sys_enabled(s),
                          &s->memmap[VIRT_PCIE_ECAM],
                          &s->memmap[VIRT_PCIE_PIO],
                          &s->memmap[VIRT_PCIE_MMIO],
                          &virt_high_pcie_memmap,
                          irq_pcie_phandle, msi_pcie_phandle,
                          iommu_sys_phandle, PCIE_IRQ);

    riscv_create_fdt_syscon(MACHINE(s)->fdt, &phandle,
                            s->memmap[VIRT_TEST].base,
                            s->memmap[VIRT_TEST].size,
                            FINISHER_RESET, FINISHER_PASS, true,
                            !s->have_rpmi);
    if (s->have_rpmi) {
        create_fdt_rpmi(s, &phandle, msi_pcie_phandle);
    }

    create_fdt_uarts(s, irq_mmio_phandle);

    riscv_create_fdt_rtc(MACHINE(s)->fdt, &s->memmap[VIRT_RTC], RTC_IRQ,
                         s->aia_type, irq_mmio_phandle);

    if (s->have_reri) {
        create_reri_nodes(s, &phandle);
    }
    create_fdt_rvtrace(s);    
    if (s->have_reri) {
        create_reri_nodes(s, &phandle);
    }

}

static void create_fdt(RISCVVirtState *s)
{
    MachineState *ms = MACHINE(s);
    uint8_t rng_seed[32];
    g_autofree char *name = NULL;

    ms->fdt = riscv_create_board_device_tree("riscv-virtio,qemu",
                                             "riscv-virtio",
                                             &s->fdt_size);

    /*
     * The "/soc/pci@..." node is needed for PCIE hotplugs
     * that might happen before finalize_fdt().
     */
    name = g_strdup_printf("/soc/pci@%"HWADDR_PRIx,
                           s->memmap[VIRT_PCIE_ECAM].base);
    qemu_fdt_add_subnode(ms->fdt, name);

    qemu_fdt_add_subnode(ms->fdt, "/chosen");

    /* Pass seed to RNG */
    qemu_guest_getrandom_nofail(rng_seed, sizeof(rng_seed));
    qemu_fdt_setprop(ms->fdt, "/chosen", "rng-seed",
                     rng_seed, sizeof(rng_seed));

    qemu_fdt_add_subnode(ms->fdt, "/aliases");

    riscv_create_fdt_flash(ms->fdt, s->memmap[VIRT_FLASH].base,
                           s->memmap[VIRT_FLASH].size / 2);
    create_fdt_fw_cfg(s);
    create_fdt_pmu(s);
}

static FWCfgState *create_fw_cfg(const MachineState *ms, hwaddr base)
{
    FWCfgState *fw_cfg;

    fw_cfg = fw_cfg_init_mem_dma(base, &address_space_memory);
    fw_cfg_add_i16(fw_cfg, FW_CFG_NB_CPUS, (uint16_t)ms->smp.cpus);

    return fw_cfg;
}

static DeviceState *virt_create_plic(const MemMapEntry *memmap, int socket,
                                     int base_hartid, int hart_count)
{
    g_autofree char *plic_hart_config = NULL;

    /* Per-socket PLIC hart topology configuration string */
    plic_hart_config = riscv_plic_hart_config_string(hart_count);

    /* Per-socket PLIC */
    return sifive_plic_create(
             get_system_memory(),
             memmap[VIRT_PLIC].base + socket * memmap[VIRT_PLIC].size,
             plic_hart_config, hart_count, base_hartid,
             VIRT_IRQCHIP_NUM_SOURCES,
             ((1U << VIRT_IRQCHIP_NUM_PRIO_BITS) - 1),
             VIRT_PLIC_PRIORITY_BASE, VIRT_PLIC_PENDING_BASE,
             VIRT_PLIC_ENABLE_BASE, VIRT_PLIC_ENABLE_STRIDE,
             VIRT_PLIC_CONTEXT_BASE,
             VIRT_PLIC_CONTEXT_STRIDE,
             memmap[VIRT_PLIC].size);
}

static void virt_build_smbios(RISCVVirtState *s)
{
    MachineClass *mc = MACHINE_GET_CLASS(s);
    MachineState *ms = MACHINE(s);
    uint8_t *smbios_tables, *smbios_anchor;
    size_t smbios_tables_len, smbios_anchor_len;
    struct smbios_phys_mem_area mem_array;
    const char *product = "QEMU Virtual Machine";

    if (kvm_enabled()) {
        product = "KVM Virtual Machine";
    }

    smbios_set_defaults("QEMU", product, mc->name);

    if (riscv_is_32bit(&s->soc[0])) {
        smbios_set_default_processor_family(0x200);
    } else {
        smbios_set_default_processor_family(0x201);
    }

    /* build the array of physical mem area from base_memmap */
    mem_array.address = s->memmap[VIRT_DRAM].base;
    mem_array.length = ms->ram_size;

    smbios_get_tables(ms, SMBIOS_ENTRY_POINT_TYPE_64,
                      &mem_array, 1,
                      &smbios_tables, &smbios_tables_len,
                      &smbios_anchor, &smbios_anchor_len,
                      &error_fatal);

    if (smbios_anchor) {
        fw_cfg_add_file(s->fw_cfg, "etc/smbios/smbios-tables",
                        smbios_tables, smbios_tables_len);
        fw_cfg_add_file(s->fw_cfg, "etc/smbios/smbios-anchor",
                        smbios_anchor, smbios_anchor_len);
    }
}

static void virt_machine_done(Notifier *notifier, void *data)
{
    RISCVVirtState *s = container_of(notifier, RISCVVirtState,
                                     machine_done);
    MachineState *machine = MACHINE(s);
    hwaddr start_addr = s->memmap[VIRT_DRAM].base;
    hwaddr firmware_end_addr;
    vaddr kernel_start_addr;
    const char *firmware_name = riscv_default_firmware_name(&s->soc[0]);
    uint64_t fdt_load_addr;
    uint64_t kernel_entry = 0;
    BlockBackend *pflash_blk0;
    RISCVBootInfo boot_info;
    uint64_t ghes_loc = 0;

    /*
     * An user provided dtb must include everything, including
     * dynamic sysbus devices. Our FDT needs to be finalized.
     */
    if (machine->dtb == NULL) {
        finalize_fdt(s);
    }

    /*
     * Only direct boot kernel is currently supported for KVM VM,
     * so the "-bios" parameter is not supported when KVM is enabled.
     */
    if (kvm_enabled()) {
        if (machine->firmware) {
            if (strcmp(machine->firmware, "none")) {
                error_report("Machine mode firmware is not supported in "
                             "combination with KVM.");
                exit(1);
            }
        } else {
            machine->firmware = g_strdup("none");
        }
    }

    riscv_boot_info_init(&boot_info, &s->soc[0]);

    firmware_end_addr = riscv_find_and_load_firmware(machine, &boot_info,
                                                     firmware_name,
                                                     &start_addr, NULL);

    pflash_blk0 = pflash_cfi01_get_blk(s->flash[0]);
    if (pflash_blk0) {
        if (machine->firmware && !strcmp(machine->firmware, "none") &&
            !kvm_enabled()) {
            /*
             * Pflash was supplied but bios is none and not KVM guest,
             * let's overwrite the address we jump to after reset to
             * the base of the flash.
             */
            start_addr = s->memmap[VIRT_FLASH].base;
        } else {
            /*
             * Pflash was supplied but either KVM guest or bios is not none.
             * In this case, base of the flash would contain S-mode payload.
             */
            riscv_setup_firmware_boot(machine);
            kernel_entry = s->memmap[VIRT_FLASH].base;
        }
    }

    if (machine->kernel_filename && !kernel_entry) {
        kernel_start_addr = riscv_calc_kernel_start_addr(&boot_info,
                                                         firmware_end_addr);
        riscv_load_kernel(machine, &boot_info, kernel_start_addr,
                          true, NULL);
        kernel_entry = boot_info.image_low_addr;
    }

    if (s->have_reri) {
        ghes_loc = riscv_compute_apei_addr(s->memmap[VIRT_DRAM].base,
                                           s->memmap[VIRT_DRAM].size,
                                           0, /* end of dram */
                                           APEI_MEM_SZ,
                                           machine);
    }

    fdt_load_addr = riscv_compute_fdt_addr(s->memmap[VIRT_DRAM].base,
                                           s->memmap[VIRT_DRAM].size,
                                           ghes_loc,
                                           machine, &boot_info);
    riscv_load_fdt(fdt_load_addr, machine->fdt);

    /* load the reset vector */
    riscv_setup_rom_reset_vec(machine, &s->soc[0], start_addr,
                              s->memmap[VIRT_MROM].base,
                              s->memmap[VIRT_MROM].size, kernel_entry,
                              fdt_load_addr);

    /*
     * Only direct boot kernel is currently supported for KVM VM,
     * So here setup kernel start address and fdt address.
     * TODO:Support firmware loading and integrate to TCG start
     */
    if (kvm_enabled()) {
        riscv_setup_direct_kernel(kernel_entry, fdt_load_addr);
    }

    virt_build_smbios(s);

    if (virt_is_acpi_enabled(s)) {
        riscv_virt_acpi_setup(s);
    }
}

/*
 * Must be called after 'soc' realize since it
 * uses CPU objs.
 */
static void virt_init_socket_trace_hw(RISCVVirtState *s, int socket_num)
{
    for (int cpu = 0; cpu < s->soc[socket_num].num_harts; cpu++) {
        RISCVCPU *cpu_ptr = &s->soc[socket_num].harts[cpu];
        DeviceState *trencoder, *ram_sink;
        uint64_t trencoder_addr, ram_sink_addr, smem_addr;
        uint32_t smem_size = TRACE_RAM_SINK_SIZE - TR_DEV_REGMAP_SIZE;

        ram_sink = qdev_new(TYPE_TRACE_RAM_SINK);

        ram_sink_addr = virt_memmap[VIRT_TR_RAM_SINKS].base +
                        TRACE_RAM_SINK_SIZE * cpu;
        /* smem is located right after ram sink base */
        smem_addr = ram_sink_addr + TR_DEV_REGMAP_SIZE;

        object_property_set_uint(OBJECT(ram_sink), "baseaddr",
                                 ram_sink_addr, &error_fatal);
        object_property_set_uint(OBJECT(ram_sink), "smemaddr",
                                 smem_addr, &error_fatal);
        object_property_set_uint(OBJECT(ram_sink), "smemsize",
                                 smem_size, &error_fatal);
        sysbus_realize_and_unref(SYS_BUS_DEVICE(ram_sink), &error_fatal);

        /*
         * We can't do object_property_set_link() because we're
         * coming after cpu.realize() (the riscv_hart obj creates
         * the CPU objs in its realize() since it has no init).
         * We need changes in how riscv_hart works to use
         * set_link() and to not manually realize the trace
         * encoder.
         *
         * For now do everything manually.
         */
        trencoder = qdev_new(TYPE_TRACE_ENCODER);
        cpu_ptr->trencoder = OBJECT(trencoder);

        trencoder_addr = virt_memmap[VIRT_TR_ENCODERS].base +
                         TR_DEV_REGMAP_SIZE * cpu;

        object_property_set_link(OBJECT(trencoder), "cpu",
                                 OBJECT(cpu_ptr), &error_fatal);
        object_property_set_int(OBJECT(trencoder), "cpu-id", cpu, &error_fatal);

        if (s->trace_log) {
            object_property_set_bool(OBJECT(trencoder), "trace-log", true, &error_fatal);
        }

        if (s->trace_dryrun && cpu == 0) {
            object_property_set_bool(OBJECT(trencoder), "dry-run", true, &error_fatal);
        }

        object_property_set_uint(OBJECT(trencoder), "baseaddr",
                                 trencoder_addr, &error_fatal);
        object_property_set_uint(OBJECT(trencoder), "dest-baseaddr",
                                 ram_sink_addr, &error_fatal);
        object_property_set_uint(OBJECT(trencoder), "ramsink-ramstart",
                                 smem_addr, &error_fatal);
        object_property_set_uint(OBJECT(trencoder), "ramsink-ramlimit",
                                 smem_addr + smem_size, &error_fatal);
        sysbus_realize_and_unref(SYS_BUS_DEVICE(trencoder), &error_fatal);
    }
}

static void virt_machine_init(MachineState *machine)
{
    RISCVVirtState *s = RISCV_VIRT_MACHINE(machine);
    MemoryRegion *system_memory = get_system_memory();
    MemoryRegion *mask_rom = g_new(MemoryRegion, 1);
    DeviceState *mmio_irqchip, *virtio_irqchip, *pcie_irqchip;
    int i, base_hartid, hart_count;
    int socket_count = riscv_socket_count(machine);
    CPUState *cpu = NULL;
    RISCVCPU *rvcpu = NULL;

    s->memmap = virt_memmap;

    /* Check socket count limit */
    if (VIRT_SOCKETS_MAX < socket_count) {
        error_report("number of sockets/nodes should be less than %d",
            VIRT_SOCKETS_MAX);
        exit(1);
    }

    if (!virt_aclint_allowed() && s->have_aclint) {
        error_report("'aclint' is only available with TCG acceleration");
        exit(1);
    }

    if (s->have_rpmi) {
#ifndef CONFIG_LIBRPMI
        error_report("RISC-V RPMI support is not compiled in");
        exit(1);
#else
        if (kvm_enabled()) {
            error_report("RISC-V RPMI support is not available with KVM");
            exit(1);
        }
#endif
    }

    /* Initialize sockets */
    mmio_irqchip = virtio_irqchip = pcie_irqchip = NULL;
    for (i = 0; i < socket_count; i++) {
        g_autofree char *soc_name = g_strdup_printf("soc%d", i);

        if (!riscv_socket_check_hartids(machine, i)) {
            error_report("discontinuous hartids in socket%d", i);
            exit(1);
        }

        base_hartid = riscv_socket_first_hartid(machine, i);
        if (base_hartid < 0) {
            error_report("can't find hartid base for socket%d", i);
            exit(1);
        }

        hart_count = riscv_socket_hart_count(machine, i);
        if (hart_count < 0) {
            error_report("can't find hart count for socket%d", i);
            exit(1);
        }

        object_initialize_child(OBJECT(machine), soc_name, &s->soc[i],
                                TYPE_RISCV_HART_ARRAY);
        object_property_set_str(OBJECT(&s->soc[i]), "cpu-type",
                                machine->cpu_type, &error_abort);
        object_property_set_int(OBJECT(&s->soc[i]), "hartid-base",
                                base_hartid, &error_abort);
        object_property_set_int(OBJECT(&s->soc[i]), "num-harts",
                                hart_count, &error_abort);
        sysbus_realize(SYS_BUS_DEVICE(&s->soc[i]), &error_fatal);

        if (tcg_enabled()  || qtest_enabled()) {
            virt_init_socket_trace_hw(s, i);
        }

        if (virt_aclint_allowed() && s->have_aclint) {
            if (s->aia_type == VIRT_AIA_TYPE_APLIC_IMSIC) {
                /* Per-socket ACLINT MTIMER */
                riscv_aclint_mtimer_create(system_memory,
                        s->memmap[VIRT_CLINT].base +
                            i * RISCV_ACLINT_DEFAULT_MTIMER_SIZE,
                        RISCV_ACLINT_DEFAULT_MTIMER_SIZE,
                        base_hartid, hart_count,
                        RISCV_ACLINT_DEFAULT_MTIMECMP,
                        RISCV_ACLINT_DEFAULT_MTIME,
                        RISCV_ACLINT_DEFAULT_TIMEBASE_FREQ, true);
            } else {
                /* Per-socket ACLINT MSWI, MTIMER, and SSWI */
                riscv_aclint_swi_create(system_memory,
                        s->memmap[VIRT_CLINT].base +
                            i * s->memmap[VIRT_CLINT].size,
                        base_hartid, hart_count, false);
                riscv_aclint_mtimer_create(system_memory,
                        s->memmap[VIRT_CLINT].base +
                            i * s->memmap[VIRT_CLINT].size +
                            RISCV_ACLINT_SWI_SIZE,
                        RISCV_ACLINT_DEFAULT_MTIMER_SIZE,
                        base_hartid, hart_count,
                        RISCV_ACLINT_DEFAULT_MTIMECMP,
                        RISCV_ACLINT_DEFAULT_MTIME,
                        RISCV_ACLINT_DEFAULT_TIMEBASE_FREQ, true);
                riscv_aclint_swi_create(system_memory,
                        s->memmap[VIRT_ACLINT_SSWI].base +
                            i * s->memmap[VIRT_ACLINT_SSWI].size,
                        base_hartid, hart_count, true);
            }
        } else if (tcg_enabled()) {
            /* Per-socket SiFive CLINT */
            riscv_aclint_swi_create(system_memory,
                    s->memmap[VIRT_CLINT].base + i * s->memmap[VIRT_CLINT].size,
                    base_hartid, hart_count, false);
            riscv_aclint_mtimer_create(system_memory,
                    s->memmap[VIRT_CLINT].base +
                    i * s->memmap[VIRT_CLINT].size + RISCV_ACLINT_SWI_SIZE,
                    RISCV_ACLINT_DEFAULT_MTIMER_SIZE, base_hartid, hart_count,
                    RISCV_ACLINT_DEFAULT_MTIMECMP, RISCV_ACLINT_DEFAULT_MTIME,
                    RISCV_ACLINT_DEFAULT_TIMEBASE_FREQ, true);
        }

        /* Per-socket interrupt controller */
        if (s->aia_type == VIRT_AIA_TYPE_NONE) {
            s->irqchip[i] = virt_create_plic(s->memmap, i,
                                             base_hartid, hart_count);
        } else {
            bool msimode = s->aia_type == VIRT_AIA_TYPE_APLIC_IMSIC;
            int imsic_bits = imsic_num_bits(s->aia_guests + 1);
            s->irqchip[i] = riscv_create_aia(system_memory, msimode,
                                             s->aia_guests,
                                             IMSIC_HART_SIZE(0),
                                             IMSIC_HART_SIZE(imsic_bits),
                                             s->num_sources,
                                             &s->memmap[VIRT_APLIC_M],
                                             &s->memmap[VIRT_APLIC_S],
                                             &s->memmap[VIRT_IMSIC_M],
                                             &s->memmap[VIRT_IMSIC_S],
                                             i, base_hartid, hart_count,
                                             VIRT_IRQCHIP_NUM_MSIS,
                                             VIRT_IRQCHIP_NUM_PRIO_BITS);
        }

        /* Try to use different IRQCHIP instance based device type */
        if (i == 0) {
            mmio_irqchip = s->irqchip[i];
            virtio_irqchip = s->irqchip[i];
            pcie_irqchip = s->irqchip[i];
        }
        if (i == 1) {
            virtio_irqchip = s->irqchip[i];
            pcie_irqchip = s->irqchip[i];
        }
        if (i == 2) {
            pcie_irqchip = s->irqchip[i];
        }
    }

    if (kvm_enabled() && virt_use_kvm_aia_aplic_imsic(s->aia_type)) {
        g_autofree RISCVAIASocket *aia_sockets =
                g_new(RISCVAIASocket, socket_count);
        for (i = 0; i < socket_count; i++) {
            aia_sockets[i].hartid_base = s->soc[i].hartid_base;
            aia_sockets[i].num_harts = s->soc[i].num_harts;
        }

        kvm_riscv_aia_create(aia_sockets, socket_count,
                             IMSIC_MMIO_GROUP_MIN_SHIFT,
                             VIRT_IRQCHIP_NUM_SOURCES, VIRT_IRQCHIP_NUM_MSIS,
                             s->memmap[VIRT_APLIC_S].base,
                             s->memmap[VIRT_IMSIC_S].base,
                             s->aia_guests);
    }

    if (riscv_is_32bit(&s->soc[0])) {
#if HOST_LONG_BITS == 64
        /* limit RAM size in a 32-bit system */
        if (machine->ram_size > 10 * GiB) {
            machine->ram_size = 10 * GiB;
            error_report("Limiting RAM size to 10 GiB");
        }
#endif
        virt_high_pcie_memmap.base = VIRT32_HIGH_PCIE_MMIO_BASE;
        virt_high_pcie_memmap.size = VIRT32_HIGH_PCIE_MMIO_SIZE;
    } else {
        virt_high_pcie_memmap.size = VIRT64_HIGH_PCIE_MMIO_SIZE;
        virt_high_pcie_memmap.base = s->memmap[VIRT_DRAM].base +
                                     machine->ram_size;
        virt_high_pcie_memmap.base =
            ROUND_UP(virt_high_pcie_memmap.base, virt_high_pcie_memmap.size);
    }

    /* register system main memory (actual RAM) */
    memory_region_add_subregion(system_memory, s->memmap[VIRT_DRAM].base,
                                machine->ram);

    /* boot rom */
    memory_region_init_rom(mask_rom, NULL, "riscv_virt_board.mrom",
                           s->memmap[VIRT_MROM].size, &error_fatal);
    memory_region_add_subregion(system_memory, s->memmap[VIRT_MROM].base,
                                mask_rom);

    /*
     * Init fw_cfg. Must be done before riscv_load_fdt, otherwise the
     * device tree cannot be altered and we get FDT_ERR_NOSPACE.
     */
    s->fw_cfg = create_fw_cfg(machine, s->memmap[VIRT_FW_CFG].base);
    rom_set_fw(s->fw_cfg);

    if (s->have_reri) {
        base_hartid = riscv_socket_first_hartid(machine, 0);
        if (base_hartid < 0) {
            error_report("can't find hartid base for socket%d", 0);
            exit(1);
        }

        hart_count = riscv_socket_hart_count(machine, 0);
        if (hart_count < 0) {
            error_report("can't find hart count for socket%d", 0);
            exit(1);
        }

        for (i = 0; i < hart_count; i++) {
            /* RERI HART device emulator */
            riscv_reri_hart_create((s->memmap[VIRT_RERI_BANK_HARTS].base + (i * RISCV_RERI_DEV_SIZE)),
                                   base_hartid + i);
        }

        /* RERI DRAM Error Bank device (system-wide) */
        s->reri_dram_dev = riscv_reri_dram_dev_create(
            s->memmap[VIRT_RERI_BANK_DRAM].base);

        if (!s->reri_dram_dev) {
            error_report("Failed to create RERI DRAM error bank device");
            exit(1);
        }

        /* Connect DRAM device GPIO to HART devices */
        for (i = 0; i < hart_count; i++) {
            cpu = cpu_by_arch_id(base_hartid + i);
            rvcpu = RISCV_CPU(cpu);

            if (riscv_cpu_claim_interrupts(rvcpu, MIP_RASLOP) < 0) {
                fprintf(stderr, "%s: Already claimed MIP_RASLOP\n", __func__);
		exit(1);
            }

            /* Connect DRAM GPIO output 0 (LOW_PRIORITY) to HART GPIO input 1 */
            qdev_connect_gpio_out(s->reri_dram_dev, 0,
                                 qdev_get_gpio_in(DEVICE(rvcpu), IRQ_RAS_HIGH));
        }
    }

    /* SiFive Test MMIO device */
    sifive_test_create(s->memmap[VIRT_TEST].base);

    for (i = 0; i < ARRAY_SIZE(s->flash); i++) {
        /* Map legacy -drive if=pflash to machine properties */
        pflash_cfi01_legacy_drive(s->flash[i],
                                  drive_get(IF_PFLASH, 0, i));
    }

    if (s->have_rpmi) {
        MachineClass *mc = MACHINE_GET_CLASS(machine);
        const CPUArchIdList *possible_cpus = mc->possible_cpu_arch_ids(machine);
        g_autofree uint32_t *rpmi_hart_ids =
            g_new0(uint32_t, machine->smp.cpus);
        RiscvRpmiConfig rpmi_cfg;

        for (i = 0; i < machine->smp.cpus; i++) {
            rpmi_hart_ids[i] = possible_cpus->cpus[i].arch_id;
        }

        rpmi_cfg = virt_rpmi_config(s, rpmi_hart_ids, machine->smp.cpus,
                                    pflash_cfi01_get_blk(s->flash[1]));
        riscv_rpmi_create(&rpmi_cfg, &error_fatal);
    }

    /* VirtIO MMIO devices */
    for (i = 0; i < VIRTIO_COUNT; i++) {
        sysbus_create_simple("virtio-mmio",
            s->memmap[VIRT_VIRTIO].base + i * s->memmap[VIRT_VIRTIO].size,
            qdev_get_gpio_in(virtio_irqchip, VIRTIO_IRQ + i));
    }

    riscv_gpex_pcie_init(system_memory, pcie_irqchip,
                   &s->memmap[VIRT_PCIE_ECAM], &s->memmap[VIRT_PCIE_MMIO],
                   &virt_high_pcie_memmap, &s->memmap[VIRT_PCIE_PIO],
                   PCIE_IRQ);

    s->platform_bus_dev = riscv_create_platform_bus(mmio_irqchip,
        &s->memmap[VIRT_PLATFORM_BUS], VIRT_PLATFORM_BUS_IRQ,
        VIRT_PLATFORM_BUS_NUM_IRQS);

    serial_mm_init(system_memory, s->memmap[VIRT_UART0].base,
        0, qdev_get_gpio_in(mmio_irqchip, UART0_IRQ), 399193,
        serial_hd(0), DEVICE_LITTLE_ENDIAN);

    if (serial_hd(1)) {
        serial_mm_init(system_memory, s->memmap[VIRT_UART1].base,
            0, qdev_get_gpio_in(mmio_irqchip, UART1_IRQ), 399193,
            serial_hd(1), DEVICE_LITTLE_ENDIAN);
        s->uart1_present = true;
    }

    sysbus_create_simple("goldfish_rtc", s->memmap[VIRT_RTC].base,
        qdev_get_gpio_in(mmio_irqchip, RTC_IRQ));

    virt_flash_map(s, system_memory);

    /* load/create device tree */
    if (machine->dtb) {
        machine->fdt = load_device_tree(machine->dtb, &s->fdt_size);
        if (!machine->fdt) {
            error_report("load_device_tree() failed");
            exit(1);
        }
    } else {
        create_fdt(s);
    }

    if (virt_is_iommu_sys_enabled(s)) {
        riscv_create_iommu_sys(mmio_irqchip, s->memmap[VIRT_IOMMU_SYS].base,
                               IOMMU_SYS_IRQ, riscv_is_32bit(&s->soc[0]));
    }

    s->machine_done.notify = virt_machine_done;
    qemu_add_machine_init_done_notifier(&s->machine_done);
}

static void virt_machine_instance_finalize(Object *obj)
{
    RISCVVirtState *s = RISCV_VIRT_MACHINE(obj);

    for (int i = 0; i < ARRAY_SIZE(s->flash); i++) {
        if (s->flash[i] && !qdev_is_realized(DEVICE(s->flash[i]))) {
            object_unref(OBJECT(s->flash[i]));
        }
    }
    g_free(s->oem_id);
    g_free(s->oem_table_id);
}

static void virt_machine_instance_init(Object *obj)
{
    RISCVVirtState *s = RISCV_VIRT_MACHINE(obj);

    virt_flash_create(s);

    s->oem_id = g_strndup(ACPI_BUILD_APPNAME6, 6);
    s->oem_table_id = g_strndup(ACPI_BUILD_APPNAME8, 8);
    s->acpi = ON_OFF_AUTO_AUTO;
    s->iommu_sys = ON_OFF_AUTO_AUTO;
    s->num_sources = VIRT_IRQCHIP_NUM_SOURCES;
}

static char *virt_get_aia_guests(Object *obj, Error **errp)
{
    RISCVVirtState *s = RISCV_VIRT_MACHINE(obj);

    return g_strdup_printf("%d", s->aia_guests);
}

static void virt_set_aia_guests(Object *obj, const char *val, Error **errp)
{
    RISCVVirtState *s = RISCV_VIRT_MACHINE(obj);

    s->aia_guests = atoi(val);
    if (s->aia_guests < 0 || s->aia_guests > VIRT_IRQCHIP_MAX_GUESTS) {
        error_setg(errp, "Invalid number of AIA IMSIC guests");
        error_append_hint(errp, "Valid values be between 0 and %d.\n",
                          VIRT_IRQCHIP_MAX_GUESTS);
    }
}

static char *virt_get_aia(Object *obj, Error **errp)
{
    RISCVVirtState *s = RISCV_VIRT_MACHINE(obj);
    const char *val;

    switch (s->aia_type) {
    case VIRT_AIA_TYPE_APLIC:
        val = "aplic";
        break;
    case VIRT_AIA_TYPE_APLIC_IMSIC:
        val = "aplic-imsic";
        break;
    default:
        val = "none";
        break;
    };

    return g_strdup(val);
}

static void virt_set_aia(Object *obj, const char *val, Error **errp)
{
    RISCVVirtState *s = RISCV_VIRT_MACHINE(obj);

    if (!strcmp(val, "none")) {
        s->aia_type = VIRT_AIA_TYPE_NONE;
    } else if (!strcmp(val, "aplic")) {
        s->aia_type = VIRT_AIA_TYPE_APLIC;
    } else if (!strcmp(val, "aplic-imsic")) {
        s->aia_type = VIRT_AIA_TYPE_APLIC_IMSIC;
    } else {
        error_setg(errp, "Invalid AIA interrupt controller type");
        error_append_hint(errp, "Valid values are none, aplic, and "
                          "aplic-imsic.\n");
    }
}

static bool virt_get_aclint(Object *obj, Error **errp)
{
    RISCVVirtState *s = RISCV_VIRT_MACHINE(obj);

    return s->have_aclint;
}

static void virt_set_aclint(Object *obj, bool value, Error **errp)
{
    RISCVVirtState *s = RISCV_VIRT_MACHINE(obj);

    s->have_aclint = value;
}

static bool virt_get_rpmi(Object *obj, Error **errp)
{
    RISCVVirtState *s = RISCV_VIRT_MACHINE(obj);

    return s->have_rpmi;
}

static void virt_set_rpmi(Object *obj, bool value, Error **errp)
{
    RISCVVirtState *s = RISCV_VIRT_MACHINE(obj);

    s->have_rpmi = value;
}

bool virt_is_iommu_sys_enabled(RISCVVirtState *s)
{
    return s->iommu_sys == ON_OFF_AUTO_ON;
}

static int virt_get_iommu_sys(Object *obj, Error **errp)
{
    RISCVVirtState *s = RISCV_VIRT_MACHINE(obj);
    return s->iommu_sys;
}

static void virt_set_iommu_sys(Object *obj, int value, Error **errp)
{
    RISCVVirtState *s = RISCV_VIRT_MACHINE(obj);
    s->iommu_sys = value;
}

static int virt_get_acpi(Object *obj, Error **errp)
{
    RISCVVirtState *s = RISCV_VIRT_MACHINE(obj);
    return s->acpi;
}

static void virt_set_acpi(Object *obj, int value, Error **errp)
{
    RISCVVirtState *s = RISCV_VIRT_MACHINE(obj);
    s->acpi = value;
}

static const HotplugHandler *
virt_machine_get_hotplug_handler(MachineState *machine, DeviceState *dev)
{
    MachineClass *mc = MACHINE_GET_CLASS(machine);
    RISCVVirtState *s = RISCV_VIRT_MACHINE(machine);

    if (device_is_dynamic_sysbus(mc, dev) ||
        object_dynamic_cast(OBJECT(dev), TYPE_VIRTIO_IOMMU_PCI) ||
        object_dynamic_cast(OBJECT(dev), TYPE_RISCV_IOMMU_PCI)) {
        s->iommu_sys = ON_OFF_AUTO_OFF;
        return HOTPLUG_HANDLER(machine);
    }

    return NULL;
}

static void virt_machine_device_plug_cb(const HotplugHandler *hotplug_dev,
                                        DeviceState *dev, Error **errp)
{
    RISCVVirtState *s = RISCV_VIRT_MACHINE(hotplug_dev);

    if (s->platform_bus_dev) {
        MachineClass *mc = MACHINE_GET_CLASS(s);

        if (device_is_dynamic_sysbus(mc, dev)) {
            platform_bus_link_device(PLATFORM_BUS_DEVICE(s->platform_bus_dev),
                                     SYS_BUS_DEVICE(dev));
        }
    }

    if (object_dynamic_cast(OBJECT(dev), TYPE_VIRTIO_IOMMU_PCI)) {
        create_fdt_virtio_iommu(s, pci_get_bdf(PCI_DEVICE(dev)));
    }

    if (object_dynamic_cast(OBJECT(dev), TYPE_RISCV_IOMMU_PCI)) {
        create_fdt_iommu(s, pci_get_bdf(PCI_DEVICE(dev)));
        s->iommu_sys = ON_OFF_AUTO_OFF;
    }
}

static void virt_machine_class_init(ObjectClass *oc, const void *data)
{
    MachineClass *mc = MACHINE_CLASS(oc);
    HotplugHandlerClass *hc = HOTPLUG_HANDLER_CLASS(oc);

    mc->desc = "RISC-V VirtIO board";
    mc->init = virt_machine_init;
    mc->max_cpus = VIRT_CPUS_MAX;
    mc->default_cpu_type = TYPE_RISCV_CPU_BASE;
    mc->block_default_type = IF_VIRTIO;
    mc->no_cdrom = 1;
    mc->pci_allow_0_address = true;
    mc->possible_cpu_arch_ids = riscv_numa_possible_cpu_arch_ids;
    mc->cpu_index_to_instance_props = riscv_numa_cpu_index_to_props;
    mc->get_default_cpu_node_id = riscv_numa_get_default_cpu_node_id;
    mc->numa_mem_supported = true;
    /* platform instead of architectural choice */
    mc->cpu_cluster_has_numa_boundary = true;
    mc->default_ram_id = "riscv_virt_board.ram";
    assert(!mc->get_hotplug_handler);
    mc->get_hotplug_handler = virt_machine_get_hotplug_handler;

    hc->plug = virt_machine_device_plug_cb;

    machine_class_allow_dynamic_sysbus_dev(mc, TYPE_RAMFB_DEVICE);
    machine_class_allow_dynamic_sysbus_dev(mc, TYPE_UEFI_VARS_SYSBUS);
#ifdef CONFIG_TPM
    machine_class_allow_dynamic_sysbus_dev(mc, TYPE_TPM_TIS_SYSBUS);
#endif

    object_class_property_add_bool(oc, "aclint", virt_get_aclint,
                                   virt_set_aclint);
    object_class_property_set_description(oc, "aclint",
                                          "(TCG only) Set on/off to "
                                          "enable/disable emulating "
                                          "ACLINT devices");


    object_class_property_add_bool(oc, "rpmi", virt_get_rpmi,
                                   virt_set_rpmi);
    object_class_property_set_description(oc, "rpmi",
                                          "Set on/off to enable/disable "
                                          "RISC-V RPMI devices; requires "
                                          "librpmi and is unavailable with "
                                          "KVM");

    object_class_property_add_str(oc, "aia", virt_get_aia,
                                  virt_set_aia);
    object_class_property_set_description(oc, "aia",
                                          "Set type of AIA interrupt "
                                          "controller. Valid values are "
                                          "none, aplic, and aplic-imsic.");

    object_class_property_add_str(oc, "aia-guests",
                                  virt_get_aia_guests,
                                  virt_set_aia_guests);
    {
        g_autofree char *str =
            g_strdup_printf("Set number of guest MMIO pages for AIA IMSIC. "
                            "Valid value should be between 0 and %d.",
                            VIRT_IRQCHIP_MAX_GUESTS);
        object_class_property_set_description(oc, "aia-guests", str);
    }

    object_class_property_add_enum(oc, "acpi", "OnOffAuto",
                                   &OnOffAuto_type_info, virt_get_acpi,
                                   virt_set_acpi);
    object_class_property_set_description(oc, "acpi",
                                          "Enable ACPI");

    object_class_property_add_enum(oc, "iommu-sys", "OnOffAuto",
                                   &OnOffAuto_type_info, virt_get_iommu_sys,
                                   virt_set_iommu_sys);
    object_class_property_set_description(oc, "iommu-sys",
                                          "Enable IOMMU platform device");

    object_class_property_add_bool(oc, "reri", virt_get_reri,
                                   virt_set_reri);
    object_class_property_set_description(oc, "reri",
                                          "Set on/off to enable/disable "
                                          "RERI support");
    object_class_property_add_bool(oc, "trace-log",
                                   virt_get_trace_log,
                                   virt_set_trace_log);

    object_class_property_add_bool(oc, "trace-dryrun",
                                   virt_get_trace_dryrun,
                                   virt_set_trace_dryrun);
}

static const TypeInfo virt_machine_typeinfo = {
    .name       = MACHINE_TYPE_NAME("virt"),
    .parent     = TYPE_MACHINE,
    .class_init = virt_machine_class_init,
    .secure     = true,
    .instance_init = virt_machine_instance_init,
    .instance_finalize = virt_machine_instance_finalize,
    .instance_size = sizeof(RISCVVirtState),
    .is_available = target_base_riscv,
    .interfaces = (const InterfaceInfo[]) {
         { TYPE_HOTPLUG_HANDLER },
         { }
    },
};

static void virt_machine_init_register_types(void)
{
    type_register_static(&virt_machine_typeinfo);
}

type_init(virt_machine_init_register_types)
