/*
 * SPDX-License-Identifier: GPL-2.0-or-later
 *
 * QTests for RISC-V RPMI devices.
 *
 * Copyright (c) 2026 Qualcomm Technologies, Inc.
 * Author:
 *  Subrahmanya Lingappa <subrahmanya.lingappa@oss.qualcomm.com>
 */

#include "qemu/osdep.h"
#include <glib/gstdio.h>
#include <libfdt.h>
#include "libqtest.h"
#include "qobject/qdict.h"

#define RPMI_SHMEM_BASE 0x10200000ULL
#define RPMI_DOORBELL_BASE 0x10230000ULL
#define RVSERVER_RPMI_SHMEM_BASE 0x110000ULL
#define RVSERVER_RPMI_DOORBELL_BASE 0x140000ULL
#define RVSERVER_RPMI_CPPC_FASTCHAN_BASE 0x130000ULL
#define RPMI_IMSIC_S_BASE 0x28000000ULL
#define RPMI_CPPC_FASTCHAN_BASE 0x10240000ULL
#define RPMI_CPPC_FASTCHAN_SIZE 0x4000
#define RPMI_CPPC_FASTCHAN_FEEDBACK_OFFSET 0x2000
#define RPMI_SLOT_SIZE 64
#define RPMI_VIRT_QUEUE_SIZE 0x7800
#define RPMI_RVSERVER_QUEUE_SIZE 0x7800
#define RPMI_QUEUE_DATA_SLOTS (rpmi_queue_size / RPMI_SLOT_SIZE - 2)

#define RPMI_A2P_HEAD rpmi_shmem_base
#define RPMI_A2P_TAIL (rpmi_shmem_base + RPMI_SLOT_SIZE)
#define RPMI_A2P_SLOT0 (rpmi_shmem_base + 2 * RPMI_SLOT_SIZE)

#define RPMI_SRVGRP_BASE 0x0001
#define RPMI_SRVGRP_SYSTEM_MSI 0x0002
#define RPMI_SRVGRP_SYSTEM_RESET 0x0003
#define RPMI_SRVGRP_SYSTEM_SUSPEND 0x0004
#define RPMI_SRVGRP_HSM 0x0005
#define RPMI_SRVGRP_CPPC 0x0006
#define RPMI_SRVGRP_CLOCK 0x0008
#define RPMI_SRVGRP_MANAGEMENT_MODE 0x000b
#define RPMI_SRVGRP_LOGGING 0x000e
#define RPMI_BASE_SRV_GET_PLATFORM_INFO 0x05
#define RPMI_BASE_SRV_PROBE_SERVICE_GROUP 0x06
#define RPMI_SYSMSI_SRV_GET_ATTRIBUTES 0x02
#define RPMI_SYSMSI_SRV_GET_MSI_ATTRIBUTES 0x03
#define RPMI_SYSMSI_SRV_SET_MSI_STATE 0x04
#define RPMI_SYSMSI_SRV_GET_MSI_STATE 0x05
#define RPMI_SYSMSI_SRV_SET_MSI_TARGET 0x06
#define RPMI_SYSMSI_SRV_GET_MSI_TARGET 0x07
#define RPMI_SYSRST_SRV_GET_ATTRIBUTES 0x02
#define RPMI_SYSRST_SRV_SYSTEM_RESET 0x03
#define RPMI_HSM_SRV_GET_HART_STATUS 0x02
#define RPMI_HSM_SRV_GET_HART_LIST 0x03
#define RPMI_HSM_SRV_GET_SUSPEND_TYPES 0x04
#define RPMI_HSM_SRV_GET_SUSPEND_INFO 0x05
#define RPMI_HSM_SRV_HART_START 0x06
#define RPMI_HSM_SRV_HART_STOP 0x07
#define RPMI_HSM_SRV_HART_SUSPEND 0x08
#define RPMI_SYSSUSP_SRV_GET_ATTRIBUTES 0x02
#define RPMI_SYSSUSP_SRV_SYSTEM_SUSPEND 0x03
#define RPMI_CPPC_SRV_PROBE_REG 0x02
#define RPMI_CPPC_SRV_READ_REG 0x03
#define RPMI_CPPC_SRV_WRITE_REG 0x04
#define RPMI_CPPC_SRV_GET_FAST_CHANNEL_REGION 0x05
#define RPMI_CPPC_SRV_GET_FAST_CHANNEL_OFFSET 0x06
#define RPMI_CPPC_SRV_GET_HART_LIST 0x07
#define RPMI_CPPC_NOMINAL_PERF 0x01
#define RPMI_CPPC_DESIRED_PERF 0x05
#define RPMI_CPPC_COUNTER_WRAPAROUND_TIME 0x0a
#define RPMI_CPPC_REFERENCE_PERF_COUNTER 0x0b
#define RPMI_CPPC_DELIVERED_PERF_COUNTER 0x0c
#define RPMI_CPPC_REG_LEN_64 64
#define RPMI_CLK_SRV_GET_NUM_CLOCKS 0x02
#define RPMI_CLK_SRV_GET_ATTRIBUTES 0x03
#define RPMI_CLK_SRV_GET_SUPPORTED_RATES 0x04
#define RPMI_CLK_SRV_SET_CONFIG 0x05
#define RPMI_CLK_SRV_GET_CONFIG 0x06
#define RPMI_CLK_SRV_SET_RATE 0x07
#define RPMI_CLK_SRV_GET_RATE 0x08
#define RPMI_CLK_RATE_MATCH_PLATFORM 0
#define RPMI_CLK_RATE_MATCH_ROUND_DOWN 1
#define RPMI_CLK_RATE_MATCH_ROUND_UP 2
#define RPMI_MM_SRV_GET_ATTRIBUTES 0x02
#define RPMI_MM_SRV_COMMUNICATE 0x03
#define RPMI_LOGGING_SRV_LOG_DATA 0x02
#define RPMI_MSG_NORMAL_REQUEST 0x00
#define RPMI_MSG_POSTED_REQUEST 0x01
#define RPMI_MSG_ACKNOWLEDGEMENT 0x02
#define RPMI_SYSRST_TYPE_SHUTDOWN 0x00
#define RPMI_SYSRST_TYPE_COLD_REBOOT 0x01
#define RPMI_SYSRST_TYPE_INVALID 0x03
#define RPMI_SYSRST_ATTRS_FLAGS_RESETTYPE 1
#define RPMI_SYS_MSI_SHUTDOWN_INDEX 0
#define RPMI_SYS_MSI_REBOOT_INDEX 1
#define RPMI_SYS_MSI_SUSPEND_INDEX 2
#define RPMI_SYS_MSI_P2A_DB_INDEX 3
#define RPMI_SYS_NUM_MSI 4
#define RPMI_FULL_SERVICE_COUNT 8
#define RPMI_SYSMSI_MSI_STATE_ENABLE 1
#define RPMI_SYSMSI_MSI_STATE_PENDING 2
#define RPMI_TOKEN 0x55aa
#define RPMI_ERR_NOTSUPP 0xfffffffeU
#define RPMI_ERR_INVALID_PARAM 0xfffffffdU
#define RPMI_ERR_INVALID_ADDR 0xfffffffbU
#define RPMI_ERR_BAD_RANGE 0xfffffff5U
#define RPMI_ERR_DENIED 0xfffffffcU
#define RPMI_HSM_HART_STATE_STARTED 0x00
#define RPMI_HSM_HART_STATE_STOPPED 0x01
#define RPMI_HSM_HART_STATE_STOP_PENDING 0x03
#define RPMI_HSM_HART_STATE_SUSPENDED 0x04
#define RPMI_HSM_HART_STATE_SUSPEND_PENDING 0x05
#define RPMI_HSM_TEST_START_ADDR 0x80000000ULL
#define RPMI_HSM_TEST_RESUME_ADDR 0x80001000ULL
#define VIRT_RPMI_CPPC_NOMINAL_PERF 30
#define VIRT_RPMI_CLOCK_COUNT 6
#define VIRT_RPMI_MM_VERSION 0x10000
#define VIRT_RPMI_PFLASH_SIZE (32 * 1024 * 1024)
#define VIRT_RPMI_MM_PFLASH_STORE_SIZE (1 * 1024 * 1024)
#define VIRT_RPMI_MM_PFLASH_STORE_OFFSET \
    (VIRT_RPMI_PFLASH_SIZE - VIRT_RPMI_MM_PFLASH_STORE_SIZE)
#define VIRT_RPMI_MM_FLASH_MAGIC 0x4d4d5052U
#define VIRT_RPMI_SHMEM_SIZE 0x20000
#define RVSERVER_RPMI_SHMEM_SIZE 0x20000
#define RPMI_MM_INPUT_OFFSET 0x3000
#define RPMI_MM_OUTPUT_OFFSET 0x3800
#define RPMI_MM_BUFFER_SIZE 0x400
#define RPMI_MM_INPUT_BASE (rpmi_shmem_base + RPMI_MM_INPUT_OFFSET)
#define RPMI_MM_OUTPUT_BASE (rpmi_shmem_base + RPMI_MM_OUTPUT_OFFSET)
#define MM_EFI_COMM_HEADER_SIZE 24
#define EFI_VAR_COMM_HEADER_SIZE 16
#define EFI_VAR_ACCESS_NAME_OFFSET 36
#define EFI_VAR_NEXT_NAME_OFFSET 24
#define EFI_VAR_FN_GET_VARIABLE 1
#define EFI_VAR_FN_GET_NEXT_VARIABLE_NAME 2
#define EFI_VAR_FN_SET_VARIABLE 3
#define EFI_SUCCESS 0ULL
#define EFI_INVALID_PARAMETER 0x8000000000000002ULL
#define EFI_BUFFER_TOO_SMALL 0x8000000000000005ULL
#define EFI_NOT_FOUND 0x800000000000000eULL
#define EFI_VARIABLE_NON_VOLATILE 0x00000001
#define EFI_VARIABLE_BOOTSERVICE_ACCESS 0x00000002
#define EFI_VARIABLE_RUNTIME_ACCESS 0x00000004

#define RPMI_P2A_ACK_BASE (rpmi_shmem_base + rpmi_queue_size)
#define RPMI_P2A_ACK_HEAD RPMI_P2A_ACK_BASE
#define RPMI_P2A_ACK_TAIL (RPMI_P2A_ACK_BASE + RPMI_SLOT_SIZE)

typedef struct RiscvRpmiQTestMachine {
    const char *machine_opts;
    uint64_t shmem_base;
    uint64_t doorbell_base;
    uint32_t queue_size;
    const char *platform_info;
    const char *reset_node;
    const char *poweroff_node;
} RiscvRpmiQTestMachine;

static const RiscvRpmiQTestMachine virt_rpmi_machine = {
    .machine_opts = "virt,rpmi=on",
    .shmem_base = RPMI_SHMEM_BASE,
    .doorbell_base = RPMI_DOORBELL_BASE,
    .queue_size = RPMI_VIRT_QUEUE_SIZE,
    .platform_info = "QEMU RISC-V virt RPMI",
    .reset_node = "/reboot",
    .poweroff_node = "/poweroff",
};

static const RiscvRpmiQTestMachine rvserver_ref_rpmi_machine = {
    .machine_opts = "riscv-server-ref,rpmi=on",
    .shmem_base = RVSERVER_RPMI_SHMEM_BASE,
    .doorbell_base = RVSERVER_RPMI_DOORBELL_BASE,
    .queue_size = RPMI_RVSERVER_QUEUE_SIZE,
    .platform_info = "QEMU RISC-V server-ref RPMI",
    .reset_node = "/reboot",
    .poweroff_node = "/poweroff",
};

static const RiscvRpmiQTestMachine rvserver_ref_legacy_machine = {
    .machine_opts = "riscv-server-ref,rpmi=off",
    .shmem_base = RVSERVER_RPMI_SHMEM_BASE,
    .doorbell_base = RVSERVER_RPMI_DOORBELL_BASE,
    .queue_size = RPMI_RVSERVER_QUEUE_SIZE,
    .platform_info = "QEMU RISC-V server-ref RPMI",
    .reset_node = "/reboot",
    .poweroff_node = "/poweroff",
};

static const RiscvRpmiQTestMachine rvserver_ref_default_machine = {
    .machine_opts = "riscv-server-ref",
    .shmem_base = RVSERVER_RPMI_SHMEM_BASE,
    .doorbell_base = RVSERVER_RPMI_DOORBELL_BASE,
    .queue_size = RPMI_RVSERVER_QUEUE_SIZE,
    .platform_info = "QEMU RISC-V server-ref RPMI",
    .reset_node = "/reboot",
    .poweroff_node = "/poweroff",
};

static uint64_t rpmi_shmem_base = RPMI_SHMEM_BASE;
static uint64_t rpmi_doorbell_base = RPMI_DOORBELL_BASE;
static uint32_t rpmi_queue_size = RPMI_VIRT_QUEUE_SIZE;
static uint64_t rpmi_response_base;

static QTestState *rpmi_qtest_init(const RiscvRpmiQTestMachine *machine,
                                   const char *extra_args);

static void rpmi_test_fdt_service_nodes(
    const RiscvRpmiQTestMachine *machine, bool has_sysmsi,
    size_t service_count, const char *extra_args)
{
    static const struct {
        const char *name;
        uint32_t service_group;
    } services[] = {
        { "sysreset", RPMI_SRVGRP_SYSTEM_RESET },
        { "hsm", RPMI_SRVGRP_HSM },
        { "suspend", RPMI_SRVGRP_SYSTEM_SUSPEND },
        { "cppc", RPMI_SRVGRP_CPPC },
        { "mm", RPMI_SRVGRP_MANAGEMENT_MODE },
        { "clock", RPMI_SRVGRP_CLOCK },
        { "logging", RPMI_SRVGRP_LOGGING },
        { "sysmsi", RPMI_SRVGRP_SYSTEM_MSI },
    };
    g_autofree char *dtb_path = NULL;
    g_autofree char *mailbox_path = NULL;
    g_autofree char *dtb = NULL;
    gsize dtb_size;
    const fdt32_t *prop;
    int mailbox_offset;
    int phandle_len;
    uint32_t mailbox_phandle;
    QDict *response;
    bool read_ok;
    int remove_result;
    QTestState *qts;

    dtb_path = g_strdup_printf("%s/riscv-rpmi-fdt-%u.dtb",
                               g_get_tmp_dir(), (unsigned)getpid());
    qts = rpmi_qtest_init(machine, extra_args);
    response = qtest_qmp(qts, "{ 'execute': 'dumpdtb', 'arguments': "
                              "{ 'filename': %s } }", dtb_path);

    read_ok = g_file_get_contents(dtb_path, &dtb, &dtb_size, NULL);
    remove_result = g_remove(dtb_path);
    qtest_quit(qts);
    g_assert_true(qdict_haskey(response, "return"));
    qobject_unref(response);
    g_assert_true(read_ok);
    g_assert_cmpint(remove_result, ==, 0);
    g_assert_cmpint(fdt_check_header(dtb), ==, 0);

    mailbox_path = g_strdup_printf("/soc/mailbox@%" PRIx64,
                                   machine->shmem_base);
    mailbox_offset = fdt_path_offset(dtb, mailbox_path);
    g_assert_cmpint(mailbox_offset, >=, 0);
    prop = fdt_getprop(dtb, mailbox_offset, "reg", &phandle_len);
    g_assert_nonnull(prop);
    g_assert_cmpint(phandle_len, >=, 8 * sizeof(*prop));
    for (unsigned int queue = 0; queue < 2; queue++) {
        g_assert_cmphex(fdt32_to_cpu(prop[4 * queue + 1]), ==,
                        machine->shmem_base + queue * machine->queue_size);
        g_assert_cmphex(fdt32_to_cpu(prop[4 * queue + 3]), ==,
                        machine->queue_size);
    }
    prop = fdt_getprop(dtb, mailbox_offset, "phandle", &phandle_len);
    g_assert_nonnull(prop);
    g_assert_cmpint(phandle_len, ==, sizeof(*prop));
    mailbox_phandle = fdt32_to_cpu(*prop);
    prop = fdt_getprop(dtb, mailbox_offset,
                       "riscv,p2a-doorbell-sysmsi-index", &phandle_len);
    if (has_sysmsi) {
        g_assert_nonnull(prop);
        g_assert_cmpint(phandle_len, ==, sizeof(*prop));
        g_assert_cmpuint(fdt32_to_cpu(*prop), ==, RPMI_SYS_MSI_P2A_DB_INDEX);
        g_assert_cmpint(fdt_path_offset(dtb, "/rpmi-clk"), >=, 0);
        g_assert_cmpint(fdt_path_offset(dtb, "/rpmi-system-msi"), >=, 0);
    } else {
        g_assert_null(prop);
        g_assert_cmpint(phandle_len, ==, -FDT_ERR_NOTFOUND);
    }

    g_assert_cmpuint(service_count, <=, ARRAY_SIZE(services));
    for (size_t i = 0; i < service_count; i++) {
        g_autofree char *service_path =
            g_strdup_printf("/soc/%s", services[i].name);
        int service_offset = fdt_path_offset(dtb, service_path);
        int child_offset = fdt_subnode_offset(dtb, mailbox_offset,
                                              services[i].name);
        int mboxes_len;

        g_assert_cmpint(service_offset, >=, 0);
        g_assert_cmpint(child_offset, ==, -FDT_ERR_NOTFOUND);
        prop = fdt_getprop(dtb, service_offset, "mboxes", &mboxes_len);
        g_assert_nonnull(prop);
        g_assert_cmpint(mboxes_len, ==, 2 * sizeof(*prop));
        g_assert_cmphex(fdt32_to_cpu(prop[0]), ==, mailbox_phandle);
        g_assert_cmphex(fdt32_to_cpu(prop[1]), ==,
                        services[i].service_group);
    }

    g_assert_cmpint(fdt_path_offset(dtb, machine->reset_node), ==,
                    -FDT_ERR_NOTFOUND);
    g_assert_cmpint(fdt_path_offset(dtb, machine->poweroff_node), ==,
                    -FDT_ERR_NOTFOUND);
}

static void test_rpmi_virt_fdt_without_imsic(void)
{
    g_autofree char *dtb_path = NULL;
    g_autofree char *dtb = NULL;
    gsize dtb_size;
    const fdt32_t *prop;
    int mailbox_offset;
    int prop_len;
    QDict *response;
    bool read_ok;
    int remove_result;
    QTestState *qts;

    dtb_path = g_strdup_printf("%s/riscv-rpmi-fdt-no-imsic-%u.dtb",
                               g_get_tmp_dir(), (unsigned)getpid());
    qts = rpmi_qtest_init(&virt_rpmi_machine,
                          ",aia=none -display none -S");
    response = qtest_qmp(qts, "{ 'execute': 'dumpdtb', 'arguments': "
                              "{ 'filename': %s } }", dtb_path);

    read_ok = g_file_get_contents(dtb_path, &dtb, &dtb_size, NULL);
    remove_result = g_remove(dtb_path);
    qtest_quit(qts);
    g_assert_true(qdict_haskey(response, "return"));
    qobject_unref(response);
    g_assert_true(read_ok);
    g_assert_cmpint(remove_result, ==, 0);
    g_assert_cmpint(fdt_check_header(dtb), ==, 0);

    mailbox_offset = fdt_path_offset(dtb, "/soc/mailbox@10200000");
    g_assert_cmpint(mailbox_offset, >=, 0);
    prop = fdt_getprop(dtb, mailbox_offset,
                       "riscv,p2a-doorbell-sysmsi-index", &prop_len);
    g_assert_null(prop);
    g_assert_cmpint(prop_len, ==, -FDT_ERR_NOTFOUND);
    g_assert_cmpint(fdt_path_offset(dtb, "/rpmi-clk"), ==,
                    -FDT_ERR_NOTFOUND);
    g_assert_cmpint(fdt_path_offset(dtb, "/rpmi-system-msi"), ==,
                    -FDT_ERR_NOTFOUND);
}

static void test_rpmi_doorbell_unsupported_values(void)
{
    const uint32_t values[] = { 0, 2, UINT32_MAX };
    QTestState *qts = rpmi_qtest_init(&virt_rpmi_machine, "");

    qtest_writew(qts, RPMI_A2P_SLOT0, RPMI_SRVGRP_BASE);
    qtest_writeb(qts, RPMI_A2P_SLOT0 + 2, RPMI_BASE_SRV_GET_PLATFORM_INFO);
    qtest_writew(qts, RPMI_A2P_SLOT0 + 6, RPMI_TOKEN);
    qtest_writel(qts, RPMI_A2P_TAIL, 1);
    for (size_t i = 0; i < ARRAY_SIZE(values); i++) {
        qtest_writel(qts, RPMI_DOORBELL_BASE, values[i]);
        g_assert_cmphex(qtest_readl(qts, RPMI_DOORBELL_BASE), ==, 0);
        g_assert_cmphex(qtest_readl(qts, RPMI_A2P_HEAD), ==, 0);
        g_assert_cmphex(qtest_readl(qts, RPMI_P2A_ACK_TAIL), ==, 0);
    }
    qtest_writel(qts, RPMI_DOORBELL_BASE, 1);
    g_assert_cmphex(qtest_readl(qts, RPMI_A2P_HEAD), ==, 1);
    g_assert_cmphex(qtest_readl(qts, RPMI_P2A_ACK_TAIL), ==, 1);
    qtest_system_reset(qts);
    g_assert_cmphex(qtest_readl(qts, RPMI_DOORBELL_BASE), ==, 0);
    qtest_quit(qts);
}

static void test_rpmi_virt_fdt_service_nodes(void)
{
    rpmi_test_fdt_service_nodes(&virt_rpmi_machine, true,
                                RPMI_FULL_SERVICE_COUNT,
                                ",aia=aplic-imsic -display none -S");
}

static void test_rpmi_rvserver_ref_fdt_service_nodes(void)
{
    rpmi_test_fdt_service_nodes(&rvserver_ref_rpmi_machine, true,
                                RPMI_FULL_SERVICE_COUNT,
                                " -display none -S");
}

static void rpmi_test_fdt_legacy_nodes(
    const RiscvRpmiQTestMachine *machine)
{
    g_autofree char *dtb_path = NULL;
    g_autofree char *dtb = NULL;
    gsize dtb_size;
    QTestState *qts;

    dtb_path = g_strdup_printf("%s/riscv-rpmi-fdt-legacy-%u.dtb",
                               g_get_tmp_dir(), (unsigned)getpid());
    qts = rpmi_qtest_init(machine, " -display none -S");
    qtest_qmp_assert_success(qts,
                             "{ 'execute': 'dumpdtb', 'arguments': "
                             "{ 'filename': %s } }", dtb_path);
    qtest_quit(qts);

    g_assert_true(g_file_get_contents(dtb_path, &dtb, &dtb_size, NULL));
    g_assert_cmpint(fdt_check_header(dtb), ==, 0);
    g_assert_cmpint(fdt_path_offset(dtb, machine->reset_node), >=, 0);
    g_assert_cmpint(fdt_path_offset(dtb, machine->poweroff_node), >=, 0);
    g_assert_cmpint(fdt_path_offset(dtb, "/soc/mailbox@110000"), ==,
                    -FDT_ERR_NOTFOUND);
    g_assert_cmpint(fdt_path_offset(dtb, "/soc/sysreset"), ==,
                    -FDT_ERR_NOTFOUND);
    g_assert_cmpint(g_remove(dtb_path), ==, 0);
}

static void test_rpmi_rvserver_ref_fdt_legacy_nodes(void)
{
    rpmi_test_fdt_legacy_nodes(&rvserver_ref_legacy_machine);
}

static QTestState *rpmi_qtest_init(const RiscvRpmiQTestMachine *machine,
                                   const char *extra_args)
{
    rpmi_shmem_base = machine->shmem_base;
    rpmi_doorbell_base = machine->doorbell_base;
    rpmi_queue_size = machine->queue_size;

    return qtest_initf("-machine %s%s", machine->machine_opts, extra_args);
}

static uint64_t rpmi_queue_slot(uint64_t queue_base, uint32_t index)
{
    return queue_base + (index + 2) * RPMI_SLOT_SIZE;
}

static void rpmi_send_request(QTestState *qts, uint16_t service_group,
                              uint8_t service_id, uint8_t request_type,
                              const uint32_t *data, size_t data_words)
{
    uint32_t tail = qtest_readl(qts, RPMI_A2P_TAIL);
    uint64_t slot = rpmi_queue_slot(rpmi_shmem_base, tail);
    size_t i;

    qtest_writew(qts, slot, service_group);
    qtest_writeb(qts, slot + 2, service_id);
    qtest_writeb(qts, slot + 3, request_type);
    qtest_writew(qts, slot + 4, data_words * sizeof(*data));
    qtest_writew(qts, slot + 6, RPMI_TOKEN);

    for (i = 0; i < data_words; i++) {
        qtest_writel(qts, slot + 8 + i * sizeof(*data), data[i]);
    }

    g_test_message(
        "RPMI_A2P_REQ shmem=0x%016" PRIx64 " doorbell=0x%016" PRIx64
        " group=0x%04x service=0x%02x type=0x%02x data_len=%zu"
        " token=0x%04x a2p_tail=%u slot=0x%016" PRIx64,
        (uint64_t)rpmi_shmem_base, (uint64_t)rpmi_doorbell_base,
        service_group, service_id, request_type, data_words * sizeof(*data),
        RPMI_TOKEN, tail, slot);

    qtest_writel(qts, RPMI_A2P_TAIL, (tail + 1) % RPMI_QUEUE_DATA_SLOTS);
    qtest_writel(qts, rpmi_doorbell_base, 1);
}

static uint32_t rpmi_response_word(QTestState *qts, unsigned int word)
{
    return qtest_readl(qts, rpmi_response_base + 8 + word * sizeof(uint32_t));
}

static uint64_t rpmi_response_u64(QTestState *qts, unsigned int word)
{
    return rpmi_response_word(qts, word) |
           ((uint64_t)rpmi_response_word(qts, word + 1) << 32);
}

static void rpmi_expect_ack(QTestState *qts, uint16_t service_group,
                            uint8_t service_id, uint16_t data_len)
{
    uint32_t head = qtest_readl(qts, RPMI_P2A_ACK_HEAD);
    uint32_t tail = qtest_readl(qts, RPMI_P2A_ACK_TAIL);

    g_assert_cmphex(tail, !=, head);
    rpmi_response_base = rpmi_queue_slot(RPMI_P2A_ACK_BASE, head);
    g_assert_cmphex(qtest_readw(qts, rpmi_response_base), ==, service_group);
    g_assert_cmphex(qtest_readb(qts, rpmi_response_base + 2), ==,
                    service_id);
    g_assert_cmphex(qtest_readb(qts, rpmi_response_base + 3), ==,
                    RPMI_MSG_ACKNOWLEDGEMENT);
    g_assert_cmphex(qtest_readw(qts, rpmi_response_base + 4), ==, data_len);
    g_assert_cmphex(qtest_readw(qts, rpmi_response_base + 6), ==,
                    RPMI_TOKEN);
    g_test_message(
        "RPMI_P2A_ACK shmem=0x%016" PRIx64
        " group=0x%04x service=0x%02x type=0x%02x data_len=%u"
        " token=0x%04x p2a_head=%u slot=0x%016" PRIx64
        " status=0x%08x",
        (uint64_t)rpmi_shmem_base, service_group, service_id,
        RPMI_MSG_ACKNOWLEDGEMENT, data_len, RPMI_TOKEN, head,
        rpmi_response_base,
        data_len >= sizeof(uint32_t) ? rpmi_response_word(qts, 0) : 0);
    qtest_writel(qts, RPMI_P2A_ACK_HEAD, (head + 1) % RPMI_QUEUE_DATA_SLOTS);
}

static void rpmi_send_sysreset(QTestState *qts, uint32_t reset_type,
                               uint8_t request_type)
{
    rpmi_send_request(qts, RPMI_SRVGRP_SYSTEM_RESET,
                      RPMI_SYSRST_SRV_SYSTEM_RESET, request_type,
                      &reset_type, 1);
}

static void rpmi_expect_qemu_failure(const char *extra_args,
                                     const char *stderr_needle)
{
    g_autoptr(GError) error = NULL;
    g_auto(GStrv) split_args = NULL;
    g_autoptr(GPtrArray) argv = g_ptr_array_new();
    g_autofree char *stderr_data = NULL;
    gint wait_status;
    gboolean spawned;

    g_assert_true(g_shell_parse_argv(extra_args, NULL, &split_args, &error));
    g_assert_no_error(error);

    g_ptr_array_add(argv, (gpointer)qtest_qemu_binary(NULL));
    for (char **arg = split_args; *arg; arg++) {
        g_ptr_array_add(argv, *arg);
    }
    g_ptr_array_add(argv, NULL);

    spawned = g_spawn_sync(NULL, (char **)argv->pdata, NULL,
                           G_SPAWN_STDOUT_TO_DEV_NULL,
                           NULL, NULL, NULL, &stderr_data,
                           &wait_status, &error);
    g_assert_true(spawned);
    g_assert_no_error(error);
    g_assert_true(!WIFEXITED(wait_status) ||
                  WEXITSTATUS(wait_status) != EXIT_SUCCESS);
    g_assert_nonnull(stderr_data);
    g_assert_nonnull(strstr(stderr_data, stderr_needle));
}

static void test_rpmi_machine_realize_off(void)
{
    QTestState *qts;

    qts = qtest_init("-machine virt,rpmi=off");
    qtest_quit(qts);
}

static void test_rpmi_machine_rejects_too_many_harts(void)
{
    rpmi_expect_qemu_failure(
        "-machine virt,rpmi=on -smp 513 -display none -S",
        "max CPUs supported by machine 'virt' is 512");
}

static void rpmi_check_platform_info(QTestState *qts, const char *expected)
{
    size_t expected_len = strlen(expected) + 1;
    size_t i;

    rpmi_send_request(qts, RPMI_SRVGRP_BASE,
                      RPMI_BASE_SRV_GET_PLATFORM_INFO,
                      RPMI_MSG_NORMAL_REQUEST, NULL, 0);

    rpmi_expect_ack(qts, RPMI_SRVGRP_BASE,
                    RPMI_BASE_SRV_GET_PLATFORM_INFO,
                    2 * sizeof(uint32_t) + expected_len);
    g_assert_cmphex(rpmi_response_word(qts, 0), ==, 0);
    g_assert_cmphex(rpmi_response_word(qts, 1), ==, expected_len);
    for (i = 0; i < expected_len; i++) {
        g_assert_cmphex(qtest_readb(qts, rpmi_response_base + 16 + i), ==,
                        expected[i]);
    }
}

static void rpmi_test_platform_info(const RiscvRpmiQTestMachine *machine)
{
    QTestState *qts;

    qts = rpmi_qtest_init(machine, "");
    rpmi_check_platform_info(qts, machine->platform_info);

    qtest_quit(qts);
}

static void test_rpmi_base_platform_info(void)
{
    rpmi_test_platform_info(&virt_rpmi_machine);
}

static void rpmi_probe_group(QTestState *qts, uint32_t service_group,
                             bool present)
{
    rpmi_send_request(qts, RPMI_SRVGRP_BASE,
                      RPMI_BASE_SRV_PROBE_SERVICE_GROUP,
                      RPMI_MSG_NORMAL_REQUEST, &service_group, 1);

    rpmi_expect_ack(qts, RPMI_SRVGRP_BASE,
                    RPMI_BASE_SRV_PROBE_SERVICE_GROUP,
                    2 * sizeof(uint32_t));
    g_assert_cmphex(rpmi_response_word(qts, 0), ==, 0);
    if (present) {
        g_assert_cmphex(rpmi_response_word(qts, 1), !=, 0);
    } else {
        g_assert_cmphex(rpmi_response_word(qts, 1), ==, 0);
    }
}

static void rpmi_check_service_groups(QTestState *qts)
{
    rpmi_probe_group(qts, RPMI_SRVGRP_BASE, true);
    qtest_system_reset(qts);
    rpmi_probe_group(qts, RPMI_SRVGRP_SYSTEM_RESET, true);
    qtest_system_reset(qts);
    rpmi_probe_group(qts, RPMI_SRVGRP_HSM, true);
    qtest_system_reset(qts);
    rpmi_probe_group(qts, RPMI_SRVGRP_SYSTEM_SUSPEND, true);
}

static void rpmi_check_all_service_groups(QTestState *qts)
{
    rpmi_check_service_groups(qts);
    qtest_system_reset(qts);
    rpmi_probe_group(qts, RPMI_SRVGRP_CPPC, true);
    qtest_system_reset(qts);
    rpmi_probe_group(qts, RPMI_SRVGRP_SYSTEM_MSI, true);
    qtest_system_reset(qts);
    rpmi_probe_group(qts, RPMI_SRVGRP_CLOCK, true);
    qtest_system_reset(qts);
    rpmi_probe_group(qts, RPMI_SRVGRP_MANAGEMENT_MODE, true);
    qtest_system_reset(qts);
    rpmi_probe_group(qts, RPMI_SRVGRP_LOGGING, true);
}

static void test_rpmi_base_probe_service_groups(void)
{
    QTestState *qts;

    qts = rpmi_qtest_init(&virt_rpmi_machine, ",aia=aplic-imsic");
    rpmi_check_all_service_groups(qts);

    qtest_quit(qts);
}

static void test_rpmi_base_probe_sysmsi_without_imsic(void)
{
    QTestState *qts;

    qts = rpmi_qtest_init(&virt_rpmi_machine, ",aia=none");
    rpmi_probe_group(qts, RPMI_SRVGRP_SYSTEM_RESET, true);
    qtest_system_reset(qts);
    rpmi_probe_group(qts, RPMI_SRVGRP_HSM, true);
    qtest_system_reset(qts);
    rpmi_probe_group(qts, RPMI_SRVGRP_SYSTEM_SUSPEND, true);
    qtest_system_reset(qts);
    rpmi_probe_group(qts, RPMI_SRVGRP_CPPC, true);
    qtest_system_reset(qts);
    rpmi_probe_group(qts, RPMI_SRVGRP_CLOCK, false);
    qtest_system_reset(qts);
    rpmi_probe_group(qts, RPMI_SRVGRP_MANAGEMENT_MODE, true);
    qtest_system_reset(qts);
    rpmi_probe_group(qts, RPMI_SRVGRP_SYSTEM_MSI, false);

    qtest_quit(qts);
}

static void test_rpmi_rvserver_ref_machine_realize_off(void)
{
    QTestState *qts;

    qts = rpmi_qtest_init(&rvserver_ref_legacy_machine, "");
    qtest_quit(qts);
}

static void test_rpmi_rvserver_ref_machine_realize_default(void)
{
    QTestState *qts;

    qts = rpmi_qtest_init(&rvserver_ref_default_machine, "");
    qtest_quit(qts);
}

static void test_rpmi_rvserver_ref_fdt_default_nodes(void)
{
    rpmi_test_fdt_legacy_nodes(&rvserver_ref_default_machine);
}

static void test_rpmi_rvserver_ref_platform_info(void)
{
    rpmi_test_platform_info(&rvserver_ref_rpmi_machine);
}

static void test_rpmi_rvserver_ref_probe_service_groups(void)
{
    QTestState *qts = rpmi_qtest_init(&rvserver_ref_rpmi_machine, "");

    rpmi_check_all_service_groups(qts);
    qtest_quit(qts);
}

static void test_rpmi_rvserver_ref_extended_service_ops(void)
{
    QTestState *qts;
    uint32_t cppc_region[] = { 0 };
    uint32_t logging_data[] = { 1, 1, 0x11223344 };

    qts = rpmi_qtest_init(&rvserver_ref_rpmi_machine, "");

    rpmi_send_request(qts, RPMI_SRVGRP_CPPC,
                      RPMI_CPPC_SRV_GET_FAST_CHANNEL_REGION,
                      RPMI_MSG_NORMAL_REQUEST, cppc_region,
                      ARRAY_SIZE(cppc_region));
    rpmi_expect_ack(qts, RPMI_SRVGRP_CPPC,
                    RPMI_CPPC_SRV_GET_FAST_CHANNEL_REGION,
                    9 * sizeof(uint32_t));
    g_assert_cmphex(rpmi_response_word(qts, 0), ==, 0);
    g_assert_cmphex(rpmi_response_word(qts, 2), ==,
                    RVSERVER_RPMI_CPPC_FASTCHAN_BASE);
    g_assert_cmphex(rpmi_response_word(qts, 4), ==,
                    RPMI_CPPC_FASTCHAN_SIZE);
    qtest_writel(qts, RVSERVER_RPMI_CPPC_FASTCHAN_BASE, 33);
    qtest_writel(qts, rpmi_doorbell_base, 1);
    g_assert_cmphex(qtest_readq(qts, RVSERVER_RPMI_CPPC_FASTCHAN_BASE +
                                RPMI_CPPC_FASTCHAN_FEEDBACK_OFFSET), ==,
                    3000000000ULL);

    qtest_system_reset(qts);
    rpmi_send_request(qts, RPMI_SRVGRP_CLOCK, RPMI_CLK_SRV_GET_NUM_CLOCKS,
                      RPMI_MSG_NORMAL_REQUEST, NULL, 0);
    rpmi_expect_ack(qts, RPMI_SRVGRP_CLOCK, RPMI_CLK_SRV_GET_NUM_CLOCKS,
                    2 * sizeof(uint32_t));
    g_assert_cmphex(rpmi_response_word(qts, 0), ==, 0);
    g_assert_cmphex(rpmi_response_word(qts, 1), ==, VIRT_RPMI_CLOCK_COUNT);

    qtest_system_reset(qts);
    rpmi_send_request(qts, RPMI_SRVGRP_SYSTEM_MSI,
                      RPMI_SYSMSI_SRV_GET_ATTRIBUTES,
                      RPMI_MSG_NORMAL_REQUEST, NULL, 0);
    rpmi_expect_ack(qts, RPMI_SRVGRP_SYSTEM_MSI,
                    RPMI_SYSMSI_SRV_GET_ATTRIBUTES, 4 * sizeof(uint32_t));
    g_assert_cmphex(rpmi_response_word(qts, 0), ==, 0);
    g_assert_cmphex(rpmi_response_word(qts, 1), ==, RPMI_SYS_NUM_MSI);

    qtest_system_reset(qts);
    rpmi_send_request(qts, RPMI_SRVGRP_MANAGEMENT_MODE,
                      RPMI_MM_SRV_GET_ATTRIBUTES,
                      RPMI_MSG_NORMAL_REQUEST, NULL, 0);
    rpmi_expect_ack(qts, RPMI_SRVGRP_MANAGEMENT_MODE,
                    RPMI_MM_SRV_GET_ATTRIBUTES, 5 * sizeof(uint32_t));
    g_assert_cmphex(rpmi_response_word(qts, 0), ==, 0);
    g_assert_cmphex(rpmi_response_word(qts, 1), ==, VIRT_RPMI_MM_VERSION);
    g_assert_cmphex(rpmi_response_word(qts, 2), ==,
                    RVSERVER_RPMI_SHMEM_BASE);
    g_assert_cmphex(rpmi_response_word(qts, 3), ==, 0);
    g_assert_cmphex(rpmi_response_word(qts, 4), ==,
                    RVSERVER_RPMI_SHMEM_SIZE);

    qtest_system_reset(qts);
    rpmi_send_request(qts, RPMI_SRVGRP_LOGGING,
                      RPMI_LOGGING_SRV_LOG_DATA,
                      RPMI_MSG_NORMAL_REQUEST, logging_data,
                      ARRAY_SIZE(logging_data));
    rpmi_expect_ack(qts, RPMI_SRVGRP_LOGGING,
                    RPMI_LOGGING_SRV_LOG_DATA, sizeof(uint32_t));
    g_assert_cmphex(rpmi_response_word(qts, 0), ==, 0);

    qtest_quit(qts);
}

static void rpmi_check_hsm_hart_list(QTestState *qts, uint32_t hart_count)
{
    uint32_t start_index = 0;

    rpmi_send_request(qts, RPMI_SRVGRP_HSM, RPMI_HSM_SRV_GET_HART_LIST,
                      RPMI_MSG_NORMAL_REQUEST, &start_index, 1);

    rpmi_expect_ack(qts, RPMI_SRVGRP_HSM, RPMI_HSM_SRV_GET_HART_LIST,
                    (3 + hart_count) * sizeof(uint32_t));
    g_assert_cmphex(rpmi_response_word(qts, 0), ==, 0);
    g_assert_cmphex(rpmi_response_word(qts, 1), ==, 0);
    g_assert_cmphex(rpmi_response_word(qts, 2), ==, hart_count);
    for (uint32_t i = 0; i < hart_count; i++) {
        g_assert_cmphex(rpmi_response_word(qts, i + 3), ==, i);
    }
}

static void rpmi_test_hsm_hart_list(const RiscvRpmiQTestMachine *machine,
                                    const char *extra_args)
{
    QTestState *qts;

    qts = rpmi_qtest_init(machine, extra_args);
    rpmi_check_hsm_hart_list(qts, 4);

    qtest_quit(qts);
}

static void test_rpmi_rvserver_ref_hsm_hart_list(void)
{
    rpmi_test_hsm_hart_list(&rvserver_ref_rpmi_machine, " -smp 4");
}

static void test_rpmi_sysreset_attrs(void)
{
    static const struct {
        uint32_t reset_type;
        uint32_t expected_attrs;
    } cases[] = {
        { RPMI_SYSRST_TYPE_SHUTDOWN, RPMI_SYSRST_ATTRS_FLAGS_RESETTYPE },
        { RPMI_SYSRST_TYPE_COLD_REBOOT, RPMI_SYSRST_ATTRS_FLAGS_RESETTYPE },
        { RPMI_SYSRST_TYPE_INVALID, 0 },
    };
    QTestState *qts;

    qts = rpmi_qtest_init(&virt_rpmi_machine, "");
    for (size_t i = 0; i < ARRAY_SIZE(cases); i++) {
        if (i) {
            qtest_system_reset(qts);
        }
        rpmi_send_request(qts, RPMI_SRVGRP_SYSTEM_RESET,
                          RPMI_SYSRST_SRV_GET_ATTRIBUTES,
                          RPMI_MSG_NORMAL_REQUEST, &cases[i].reset_type, 1);
        rpmi_expect_ack(qts, RPMI_SRVGRP_SYSTEM_RESET,
                        RPMI_SYSRST_SRV_GET_ATTRIBUTES,
                        2 * sizeof(uint32_t));
        g_assert_cmphex(rpmi_response_word(qts, 0), ==, 0);
        g_assert_cmphex(rpmi_response_word(qts, 1), ==,
                        cases[i].expected_attrs);
    }

    qtest_quit(qts);
}

static void test_rpmi_sysreset_shutdown(void)
{
    QTestState *qts;

    qts = rpmi_qtest_init(&virt_rpmi_machine, "");
    rpmi_send_sysreset(qts, RPMI_SYSRST_TYPE_SHUTDOWN,
                       RPMI_MSG_POSTED_REQUEST);
    qtest_qmp_eventwait(qts, "SHUTDOWN");
    qtest_quit(qts);
}

static void test_rpmi_sysreset_cold_reboot(void)
{
    QTestState *qts;

    qts = rpmi_qtest_init(&virt_rpmi_machine, " -no-reboot");
    rpmi_send_sysreset(qts, RPMI_SYSRST_TYPE_COLD_REBOOT,
                       RPMI_MSG_POSTED_REQUEST);
    qtest_qmp_eventwait(qts, "SHUTDOWN");
    qtest_quit(qts);
}

static void test_rpmi_sysreset_invalid_type(void)
{
    QTestState *qts;

    qts = rpmi_qtest_init(&virt_rpmi_machine, "");
    rpmi_send_sysreset(qts, RPMI_SYSRST_TYPE_INVALID,
                       RPMI_MSG_NORMAL_REQUEST);

    rpmi_expect_ack(qts, RPMI_SRVGRP_SYSTEM_RESET,
                    RPMI_SYSRST_SRV_SYSTEM_RESET, sizeof(uint32_t));
    g_assert_cmphex(rpmi_response_word(qts, 0), ==,
                    RPMI_ERR_INVALID_PARAM);

    qtest_quit(qts);
}

static void test_rpmi_repeated_reset_after_traffic(void)
{
    QTestState *qts;
    uint32_t reset_type = RPMI_SYSRST_TYPE_SHUTDOWN;

    qts = rpmi_qtest_init(&virt_rpmi_machine, ",aia=aplic-imsic");
    for (uint32_t i = 0; i < 5; i++) {
        rpmi_send_request(qts, RPMI_SRVGRP_SYSTEM_RESET,
                          RPMI_SYSRST_SRV_GET_ATTRIBUTES,
                          RPMI_MSG_NORMAL_REQUEST,
                          &reset_type, 1);
        rpmi_expect_ack(qts, RPMI_SRVGRP_SYSTEM_RESET,
                        RPMI_SYSRST_SRV_GET_ATTRIBUTES,
                        2 * sizeof(uint32_t));
        g_assert_cmphex(rpmi_response_word(qts, 0), ==, 0);
        qtest_system_reset(qts);
    }
    qtest_quit(qts);
}

static void test_rpmi_reset_clears_transport(void)
{
    QTestState *qts;

    qts = rpmi_qtest_init(&virt_rpmi_machine, "");
    rpmi_send_sysreset(qts, RPMI_SYSRST_TYPE_INVALID,
                       RPMI_MSG_NORMAL_REQUEST);
    rpmi_expect_ack(qts, RPMI_SRVGRP_SYSTEM_RESET,
                    RPMI_SYSRST_SRV_SYSTEM_RESET, sizeof(uint32_t));

    qtest_system_reset(qts);

    g_assert_cmphex(qtest_readl(qts, RPMI_A2P_TAIL), ==, 0);
    g_assert_cmphex(qtest_readl(qts, RPMI_P2A_ACK_TAIL), ==, 0);
    g_assert_cmphex(qtest_readl(qts, RPMI_DOORBELL_BASE), ==, 0);

    qtest_quit(qts);
}

static void test_rpmi_doorbell_invalid_access(void)
{
    QTestState *qts;

    qts = rpmi_qtest_init(&virt_rpmi_machine, "");
    qtest_writeb(qts, RPMI_DOORBELL_BASE, 1);
    qtest_writel(qts, RPMI_DOORBELL_BASE + 4, 1);
    g_assert_cmphex(qtest_readl(qts, RPMI_DOORBELL_BASE), ==, 0);

    qtest_quit(qts);
}

static void test_rpmi_queue_bounds(void)
{
    QTestState *qts;

    qts = rpmi_qtest_init(&virt_rpmi_machine, "");
    qtest_writel(qts, RPMI_A2P_TAIL, RPMI_QUEUE_DATA_SLOTS);
    qtest_writel(qts, RPMI_DOORBELL_BASE, 1);
    g_assert_cmphex(qtest_readl(qts, RPMI_A2P_HEAD), ==, 0);
    g_assert_cmphex(qtest_readl(qts, RPMI_P2A_ACK_TAIL), ==, 0);

    qtest_system_reset(qts);
    qtest_writel(qts, RPMI_A2P_HEAD, RPMI_QUEUE_DATA_SLOTS - 1);
    qtest_writel(qts, RPMI_A2P_TAIL, RPMI_QUEUE_DATA_SLOTS - 1);
    qtest_writel(qts, RPMI_P2A_ACK_HEAD, RPMI_QUEUE_DATA_SLOTS - 1);
    qtest_writel(qts, RPMI_P2A_ACK_TAIL, RPMI_QUEUE_DATA_SLOTS - 1);
    rpmi_probe_group(qts, RPMI_SRVGRP_BASE, true);
    g_assert_cmphex(qtest_readl(qts, RPMI_A2P_HEAD), ==, 0);
    g_assert_cmphex(qtest_readl(qts, RPMI_A2P_TAIL), ==, 0);
    g_assert_cmphex(qtest_readl(qts, RPMI_P2A_ACK_HEAD), ==, 0);
    g_assert_cmphex(qtest_readl(qts, RPMI_P2A_ACK_TAIL), ==, 0);

    qtest_quit(qts);
}

static void test_rpmi_migration_blocked(void)
{
    QTestState *qts;
    QDict *error;
    const char *desc;

    qts = rpmi_qtest_init(&virt_rpmi_machine, " -S");
    error = qtest_qmp_assert_failure_ref(qts,
        "{ 'execute': 'migrate',"
        "  'arguments': { 'uri': 'exec:cat > /dev/null' } }");
    desc = qdict_get_try_str(error, "desc");

    g_assert_nonnull(desc);
    g_assert_nonnull(strstr(desc, "non-migratable device"));
    g_assert_nonnull(strstr(desc, "riscv-rpmi"));

    qobject_unref(error);
    qtest_quit(qts);
}

static void test_rpmi_rvserver_ref_migration_blocked(void)
{
    QTestState *qts;
    QDict *error;
    const char *desc;

    qts = rpmi_qtest_init(&rvserver_ref_rpmi_machine, " -S");
    error = qtest_qmp_assert_failure_ref(qts,
        "{ 'execute': 'migrate',"
        "  'arguments': { 'uri': 'exec:cat > /dev/null' } }");
    desc = qdict_get_try_str(error, "desc");

    g_assert_nonnull(desc);
    g_assert_nonnull(strstr(desc, "non-migratable device"));
    g_assert_nonnull(strstr(desc, "riscv-rpmi"));

    qobject_unref(error);
    qtest_quit(qts);
}

static void test_rpmi_rvserver_ref_migration_command_accepted(void)
{
    QTestState *qts;

    qts = rpmi_qtest_init(&rvserver_ref_legacy_machine, " -S");
    /* This is a policy smoke test; no migration destination is restored. */
    qtest_qmp_assert_success(qts,
        "{ 'execute': 'migrate',"
        "  'arguments': { 'uri': 'exec:cat > /dev/null' } }");
    qtest_quit(qts);
}

static void test_rpmi_hsm_hart_list(void)
{
    rpmi_test_hsm_hart_list(&virt_rpmi_machine, " -smp 4");
}

static void test_rpmi_hsm_multi_socket_hart_list(void)
{
    QTestState *qts;

    qts = rpmi_qtest_init(&virt_rpmi_machine,
                          " -smp 4,sockets=2,cores=2,threads=1");
    rpmi_check_hsm_hart_list(qts, 4);

    qtest_quit(qts);
}

static void test_rpmi_hsm_hart_status(void)
{
    QTestState *qts;
    uint32_t hart_id = 3;

    qts = rpmi_qtest_init(&virt_rpmi_machine, " -smp 4");
    rpmi_send_request(qts, RPMI_SRVGRP_HSM, RPMI_HSM_SRV_GET_HART_STATUS,
                      RPMI_MSG_NORMAL_REQUEST, &hart_id, 1);

    rpmi_expect_ack(qts, RPMI_SRVGRP_HSM, RPMI_HSM_SRV_GET_HART_STATUS,
                    2 * sizeof(uint32_t));
    g_assert_cmphex(rpmi_response_word(qts, 0), ==, 0);
    g_assert_cmphex(rpmi_response_word(qts, 1), ==,
                    RPMI_HSM_HART_STATE_STARTED);

    qtest_quit(qts);
}

static void rpmi_expect_hsm_status(QTestState *qts, uint32_t hart_id,
                                   uint32_t expected_state)
{
    rpmi_send_request(qts, RPMI_SRVGRP_HSM, RPMI_HSM_SRV_GET_HART_STATUS,
                      RPMI_MSG_NORMAL_REQUEST, &hart_id, 1);
    rpmi_expect_ack(qts, RPMI_SRVGRP_HSM, RPMI_HSM_SRV_GET_HART_STATUS,
                    2 * sizeof(uint32_t));
    g_assert_cmphex(rpmi_response_word(qts, 0), ==, 0);
    g_assert_cmphex(rpmi_response_word(qts, 1), ==, expected_state);
}

static void test_rpmi_hsm_hart_control(void)
{
    QTestState *qts;
    uint32_t hart_id = 1;
    uint32_t stop_request[] = { hart_id };
    uint32_t start_request[] = { hart_id, RPMI_HSM_TEST_START_ADDR, 0 };
    uint32_t suspend_request[] = { hart_id, 0, RPMI_HSM_TEST_RESUME_ADDR, 0 };
    uint32_t start_index = 0;
    uint32_t suspend_type = 0;

    qts = rpmi_qtest_init(&virt_rpmi_machine, " -smp 2");
    rpmi_send_request(qts, RPMI_SRVGRP_HSM, RPMI_HSM_SRV_GET_SUSPEND_TYPES,
                      RPMI_MSG_NORMAL_REQUEST, &start_index, 1);
    rpmi_expect_ack(qts, RPMI_SRVGRP_HSM, RPMI_HSM_SRV_GET_SUSPEND_TYPES,
                    4 * sizeof(uint32_t));
    g_assert_cmphex(rpmi_response_word(qts, 0), ==, 0);
    g_assert_cmphex(rpmi_response_word(qts, 1), ==, 0);
    g_assert_cmphex(rpmi_response_word(qts, 2), ==, 1);
    g_assert_cmphex(rpmi_response_word(qts, 3), ==, 0);

    qtest_system_reset(qts);
    rpmi_send_request(qts, RPMI_SRVGRP_HSM, RPMI_HSM_SRV_GET_SUSPEND_INFO,
                      RPMI_MSG_NORMAL_REQUEST, &suspend_type, 1);
    rpmi_expect_ack(qts, RPMI_SRVGRP_HSM, RPMI_HSM_SRV_GET_SUSPEND_INFO,
                    6 * sizeof(uint32_t));
    g_assert_cmphex(rpmi_response_word(qts, 0), ==, 0);

    qtest_system_reset(qts);
    rpmi_send_request(qts, RPMI_SRVGRP_HSM, RPMI_HSM_SRV_HART_STOP,
                      RPMI_MSG_NORMAL_REQUEST, stop_request,
                      ARRAY_SIZE(stop_request));
    rpmi_expect_ack(qts, RPMI_SRVGRP_HSM, RPMI_HSM_SRV_HART_STOP,
                    sizeof(uint32_t));
    g_assert_cmphex(rpmi_response_word(qts, 0), ==, 0);
    /* The qtest accelerator never runs the target hart to its next WFI. */
    rpmi_expect_hsm_status(qts, hart_id, RPMI_HSM_HART_STATE_STOP_PENDING);

    rpmi_send_request(qts, RPMI_SRVGRP_HSM, RPMI_HSM_SRV_HART_START,
                      RPMI_MSG_NORMAL_REQUEST, start_request,
                      ARRAY_SIZE(start_request));
    rpmi_expect_ack(qts, RPMI_SRVGRP_HSM, RPMI_HSM_SRV_HART_START,
                    sizeof(uint32_t));
    g_assert_cmphex(rpmi_response_word(qts, 0), ==, RPMI_ERR_DENIED);

    qtest_system_reset(qts);
    rpmi_expect_hsm_status(qts, hart_id, RPMI_HSM_HART_STATE_STARTED);
    rpmi_send_request(qts, RPMI_SRVGRP_HSM, RPMI_HSM_SRV_HART_STOP,
                      RPMI_MSG_NORMAL_REQUEST, stop_request,
                      ARRAY_SIZE(stop_request));
    rpmi_expect_ack(qts, RPMI_SRVGRP_HSM, RPMI_HSM_SRV_HART_STOP,
                    sizeof(uint32_t));
    g_assert_cmphex(rpmi_response_word(qts, 0), ==, 0);
    rpmi_expect_hsm_status(qts, hart_id, RPMI_HSM_HART_STATE_STOP_PENDING);

    qtest_quit(qts);

    qts = rpmi_qtest_init(&virt_rpmi_machine, " -smp 2");
    rpmi_send_request(qts, RPMI_SRVGRP_HSM, RPMI_HSM_SRV_HART_SUSPEND,
                      RPMI_MSG_NORMAL_REQUEST, suspend_request,
                      ARRAY_SIZE(suspend_request));
    rpmi_expect_ack(qts, RPMI_SRVGRP_HSM, RPMI_HSM_SRV_HART_SUSPEND,
                    sizeof(uint32_t));
    g_assert_cmphex(rpmi_response_word(qts, 0), ==, 0);
    /* The qtest accelerator does not execute the target hart to WFI. */
    rpmi_expect_hsm_status(qts, hart_id,
                           RPMI_HSM_HART_STATE_SUSPEND_PENDING);

    qtest_system_reset(qts);
    rpmi_expect_hsm_status(qts, hart_id, RPMI_HSM_HART_STATE_STARTED);
    rpmi_send_request(qts, RPMI_SRVGRP_HSM, RPMI_HSM_SRV_HART_SUSPEND,
                      RPMI_MSG_NORMAL_REQUEST, suspend_request,
                      ARRAY_SIZE(suspend_request));
    rpmi_expect_ack(qts, RPMI_SRVGRP_HSM, RPMI_HSM_SRV_HART_SUSPEND,
                    sizeof(uint32_t));
    g_assert_cmphex(rpmi_response_word(qts, 0), ==, 0);
    rpmi_expect_hsm_status(qts, hart_id,
                           RPMI_HSM_HART_STATE_SUSPEND_PENDING);

    qtest_quit(qts);
}

static void test_rpmi_syssusp_attrs_and_suspend(void)
{
    QTestState *qts;
    uint32_t suspend_type = 0;
    uint32_t suspend_request[] = { 0, 0, 0x80000000, 0 };

    qts = rpmi_qtest_init(&virt_rpmi_machine, " -smp 1");
    rpmi_send_request(qts, RPMI_SRVGRP_SYSTEM_SUSPEND,
                      RPMI_SYSSUSP_SRV_GET_ATTRIBUTES,
                      RPMI_MSG_NORMAL_REQUEST, &suspend_type, 1);
    rpmi_expect_ack(qts, RPMI_SRVGRP_SYSTEM_SUSPEND,
                    RPMI_SYSSUSP_SRV_GET_ATTRIBUTES,
                    2 * sizeof(uint32_t));
    g_assert_cmphex(rpmi_response_word(qts, 0), ==, 0);
    g_assert_cmphex(rpmi_response_word(qts, 1), ==, 3);

    qtest_system_reset(qts);
    rpmi_send_request(qts, RPMI_SRVGRP_SYSTEM_SUSPEND,
                      RPMI_SYSSUSP_SRV_SYSTEM_SUSPEND,
                      RPMI_MSG_NORMAL_REQUEST, suspend_request,
                      ARRAY_SIZE(suspend_request));
    rpmi_expect_ack(qts, RPMI_SRVGRP_SYSTEM_SUSPEND,
                    RPMI_SYSSUSP_SRV_SYSTEM_SUSPEND, sizeof(uint32_t));
    g_assert_cmphex(rpmi_response_word(qts, 0), ==, 0);
    qtest_qmp_eventwait(qts, "SUSPEND");
    qtest_qmp_assert_success(qts, "{ 'execute': 'system_wakeup' }");
    qtest_qmp_eventwait(qts, "WAKEUP");

    qtest_quit(qts);
}

static void rpmi_expect_syssusp_request(QTestState *qts, uint32_t hart_id,
                                        uint64_t address, uint32_t status)
{
    uint32_t request[] = { hart_id, 0, address, address >> 32 };
    QDict *response;

    g_test_message("System Suspend hart %" PRIu32 " resume address: 0x%016"
                   PRIx64, hart_id, address);
    rpmi_send_request(qts, RPMI_SRVGRP_SYSTEM_SUSPEND,
                      RPMI_SYSSUSP_SRV_SYSTEM_SUSPEND,
                      RPMI_MSG_NORMAL_REQUEST, request, ARRAY_SIZE(request));
    rpmi_expect_ack(qts, RPMI_SRVGRP_SYSTEM_SUSPEND,
                    RPMI_SYSSUSP_SRV_SYSTEM_SUSPEND, sizeof(uint32_t));
    g_assert_cmphex(rpmi_response_word(qts, 0), ==, status);
    if (status == 0) {
        qtest_qmp_eventwait(qts, "SUSPEND");
        qtest_qmp_assert_success(qts, "{ 'execute': 'system_wakeup' }");
        qtest_qmp_eventwait(qts, "WAKEUP");
    } else {
        /* query-status drains earlier events before checking for SUSPEND. */
        response = qtest_qmp(qts, "{ 'execute': 'query-status' }");
        g_assert_cmpstr(qdict_get_str(qdict_get_qdict(response, "return"),
                                     "status"), ==, "running");
        qobject_unref(response);
        response = qtest_qmp_event_ref(qts, "SUSPEND");
        g_assert_null(response);
    }
}

static void test_rpmi_syssusp_resume_address(void)
{
    const uint64_t high_ram_addr = 0x100000000ULL;
    QTestState *qts = rpmi_qtest_init(&virt_rpmi_machine,
                                      " -smp 1 -m 128M -cpu sifive-u54");

    rpmi_expect_syssusp_request(qts, 1, 0x80000000, RPMI_ERR_INVALID_PARAM);
    rpmi_expect_syssusp_request(qts, 0, 0x80000001, RPMI_ERR_INVALID_ADDR);
    rpmi_expect_syssusp_request(qts, 0, 0x10000000, RPMI_ERR_INVALID_ADDR);
    rpmi_expect_syssusp_request(qts, 0, 0x88000000, RPMI_ERR_INVALID_ADDR);
    rpmi_expect_syssusp_request(qts, 0, 0x80000002, 0);
    qtest_system_reset(qts);
    rpmi_expect_syssusp_request(qts, 0, 0x80000000, 0);
    qtest_quit(qts);

    qts = rpmi_qtest_init(&virt_rpmi_machine, " -smp 1 -m 3G -cpu rv32i");
    qtest_writeb(qts, high_ram_addr, 0x5a);
    g_assert_cmphex(qtest_readb(qts, high_ram_addr), ==, 0x5a);
    rpmi_expect_syssusp_request(qts, 0, 0x80000002, RPMI_ERR_INVALID_ADDR);
    rpmi_expect_syssusp_request(qts, 0, high_ram_addr,
                                RPMI_ERR_INVALID_ADDR);
    rpmi_expect_syssusp_request(qts, 0, 0x80000000, 0);
    qtest_quit(qts);
}

static void test_rpmi_syssusp_active_isa_alignment(void)
{
    const int csr_misa = 0x301;
    const uint64_t misa_c = 1U << 2;
    uint64_t misa = 0;
    QTestState *qts = rpmi_qtest_init(&virt_rpmi_machine,
                                      " -smp 1 -m 128M "
                                      "-cpu sifive-u54,x-misa-w=on");

    qtest_csr_call(qts, "get_csr", 0, csr_misa, &misa);
    g_assert_cmphex(misa & misa_c, ==, misa_c);
    misa &= ~misa_c;
    qtest_csr_call(qts, "set_csr", 0, csr_misa, &misa);
    qtest_csr_call(qts, "get_csr", 0, csr_misa, &misa);
    g_assert_cmphex(misa & misa_c, ==, 0);
    rpmi_expect_syssusp_request(qts, 0, 0x80000002, RPMI_ERR_INVALID_ADDR);
    rpmi_expect_syssusp_request(qts, 0, 0x80000000, 0);
    qtest_quit(qts);
}

static void test_rpmi_cppc_hart_list(void)
{
    QTestState *qts;
    uint32_t start_index = 0;

    qts = rpmi_qtest_init(&virt_rpmi_machine, " -smp 4");
    rpmi_send_request(qts, RPMI_SRVGRP_CPPC, RPMI_CPPC_SRV_GET_HART_LIST,
                      RPMI_MSG_NORMAL_REQUEST, &start_index, 1);

    rpmi_expect_ack(qts, RPMI_SRVGRP_CPPC, RPMI_CPPC_SRV_GET_HART_LIST,
                    7 * sizeof(uint32_t));
    g_assert_cmphex(rpmi_response_word(qts, 0), ==, 0);
    g_assert_cmphex(rpmi_response_word(qts, 1), ==, 0);
    g_assert_cmphex(rpmi_response_word(qts, 2), ==, 4);
    g_assert_cmphex(rpmi_response_word(qts, 3), ==, 0);
    g_assert_cmphex(rpmi_response_word(qts, 4), ==, 1);
    g_assert_cmphex(rpmi_response_word(qts, 5), ==, 2);
    g_assert_cmphex(rpmi_response_word(qts, 6), ==, 3);

    qtest_quit(qts);
}

static void test_rpmi_cppc_read_nominal_perf(void)
{
    QTestState *qts;
    uint32_t request[] = { RPMI_CPPC_NOMINAL_PERF, 0 };

    qts = rpmi_qtest_init(&virt_rpmi_machine, "");
    g_assert_cmphex(qtest_readl(qts, RPMI_CPPC_FASTCHAN_BASE), ==,
                    VIRT_RPMI_CPPC_NOMINAL_PERF);

    rpmi_send_request(qts, RPMI_SRVGRP_CPPC, RPMI_CPPC_SRV_READ_REG,
                      RPMI_MSG_NORMAL_REQUEST, request, ARRAY_SIZE(request));

    rpmi_expect_ack(qts, RPMI_SRVGRP_CPPC, RPMI_CPPC_SRV_READ_REG,
                    3 * sizeof(uint32_t));
    g_assert_cmphex(rpmi_response_word(qts, 0), ==, 0);
    g_assert_cmphex(rpmi_response_word(qts, 1), ==,
                    VIRT_RPMI_CPPC_NOMINAL_PERF);
    g_assert_cmphex(rpmi_response_word(qts, 2), ==, 0);

    qtest_quit(qts);
}

static void test_rpmi_cppc_invalid_hart(void)
{
    QTestState *qts;
    uint32_t request[] = { RPMI_CPPC_NOMINAL_PERF, 0xff };

    qts = rpmi_qtest_init(&virt_rpmi_machine, "");
    rpmi_send_request(qts, RPMI_SRVGRP_CPPC, RPMI_CPPC_SRV_READ_REG,
                      RPMI_MSG_NORMAL_REQUEST, request, ARRAY_SIZE(request));

    rpmi_expect_ack(qts, RPMI_SRVGRP_CPPC, RPMI_CPPC_SRV_READ_REG,
                    sizeof(uint32_t));
    g_assert_cmphex(rpmi_response_word(qts, 0), ==,
                    RPMI_ERR_INVALID_PARAM);

    qtest_quit(qts);
}

static void test_rpmi_cppc_fast_channel_region(void)
{
    QTestState *qts;

    qts = rpmi_qtest_init(&virt_rpmi_machine, "");
    rpmi_send_request(qts, RPMI_SRVGRP_CPPC,
                      RPMI_CPPC_SRV_GET_FAST_CHANNEL_REGION,
                      RPMI_MSG_NORMAL_REQUEST, NULL, 0);

    rpmi_expect_ack(qts, RPMI_SRVGRP_CPPC,
                    RPMI_CPPC_SRV_GET_FAST_CHANNEL_REGION,
                    9 * sizeof(uint32_t));
    g_assert_cmphex(rpmi_response_word(qts, 0), ==, 0);
    g_assert_cmphex(rpmi_response_word(qts, 1), ==, 0);
    g_assert_cmphex(rpmi_response_word(qts, 2), ==,
                    RPMI_CPPC_FASTCHAN_BASE);
    g_assert_cmphex(rpmi_response_word(qts, 3), ==, 0);
    g_assert_cmphex(rpmi_response_word(qts, 4), ==,
                    RPMI_CPPC_FASTCHAN_SIZE);
    g_assert_cmphex(rpmi_response_word(qts, 5), ==, 0);

    qtest_quit(qts);
}

static void test_rpmi_cppc_fast_channel_offset(void)
{
    QTestState *qts;
    uint32_t hart_id = 1;

    qts = rpmi_qtest_init(&virt_rpmi_machine, " -smp 2");
    g_assert_cmphex(qtest_readl(qts, RPMI_CPPC_FASTCHAN_BASE + 8), ==,
                    VIRT_RPMI_CPPC_NOMINAL_PERF);

    rpmi_send_request(qts, RPMI_SRVGRP_CPPC,
                      RPMI_CPPC_SRV_GET_FAST_CHANNEL_OFFSET,
                      RPMI_MSG_NORMAL_REQUEST, &hart_id, 1);

    rpmi_expect_ack(qts, RPMI_SRVGRP_CPPC,
                    RPMI_CPPC_SRV_GET_FAST_CHANNEL_OFFSET,
                    5 * sizeof(uint32_t));
    g_assert_cmphex(rpmi_response_word(qts, 0), ==, 0);
    g_assert_cmphex(rpmi_response_word(qts, 1), ==, 8);
    g_assert_cmphex(rpmi_response_word(qts, 2), ==, 0);
    g_assert_cmphex(rpmi_response_word(qts, 3), ==,
                    RPMI_CPPC_FASTCHAN_FEEDBACK_OFFSET + 8);
    g_assert_cmphex(rpmi_response_word(qts, 4), ==, 0);

    qtest_quit(qts);
}

static void test_rpmi_cppc_counters_and_depth(void)
{
    QTestState *qts;
    uint32_t probe_reference[] = { RPMI_CPPC_REFERENCE_PERF_COUNTER, 0 };
    uint32_t probe_delivered[] = { RPMI_CPPC_DELIVERED_PERF_COUNTER, 0 };
    uint32_t probe_wrap[] = { RPMI_CPPC_COUNTER_WRAPAROUND_TIME, 0 };
    uint32_t read_reference[] = { RPMI_CPPC_REFERENCE_PERF_COUNTER, 0 };
    uint32_t read_delivered[] = { RPMI_CPPC_DELIVERED_PERF_COUNTER, 0 };
    uint32_t read_wrap[] = { RPMI_CPPC_COUNTER_WRAPAROUND_TIME, 0 };
    uint64_t reference_before;
    uint64_t reference_after;
    uint64_t delivered_before;
    uint64_t delivered_after;
    uint64_t delivered_after_lower;

    qts = rpmi_qtest_init(&virt_rpmi_machine, "");
    rpmi_send_request(qts, RPMI_SRVGRP_CPPC, RPMI_CPPC_SRV_PROBE_REG,
                      RPMI_MSG_NORMAL_REQUEST, probe_reference,
                      ARRAY_SIZE(probe_reference));
    rpmi_expect_ack(qts, RPMI_SRVGRP_CPPC, RPMI_CPPC_SRV_PROBE_REG,
                    2 * sizeof(uint32_t));
    g_assert_cmphex(rpmi_response_word(qts, 0), ==, 0);
    g_assert_cmphex(rpmi_response_word(qts, 1), ==, RPMI_CPPC_REG_LEN_64);

    qtest_system_reset(qts);
    rpmi_send_request(qts, RPMI_SRVGRP_CPPC, RPMI_CPPC_SRV_PROBE_REG,
                      RPMI_MSG_NORMAL_REQUEST, probe_delivered,
                      ARRAY_SIZE(probe_delivered));
    rpmi_expect_ack(qts, RPMI_SRVGRP_CPPC, RPMI_CPPC_SRV_PROBE_REG,
                    2 * sizeof(uint32_t));
    g_assert_cmphex(rpmi_response_word(qts, 0), ==, 0);
    g_assert_cmphex(rpmi_response_word(qts, 1), ==, RPMI_CPPC_REG_LEN_64);

    qtest_system_reset(qts);
    rpmi_send_request(qts, RPMI_SRVGRP_CPPC, RPMI_CPPC_SRV_PROBE_REG,
                      RPMI_MSG_NORMAL_REQUEST, probe_wrap,
                      ARRAY_SIZE(probe_wrap));
    rpmi_expect_ack(qts, RPMI_SRVGRP_CPPC, RPMI_CPPC_SRV_PROBE_REG,
                    2 * sizeof(uint32_t));
    g_assert_cmphex(rpmi_response_word(qts, 0), ==, 0);
    g_assert_cmphex(rpmi_response_word(qts, 1), ==, RPMI_CPPC_REG_LEN_64);

    qtest_system_reset(qts);
    rpmi_send_request(qts, RPMI_SRVGRP_CPPC, RPMI_CPPC_SRV_READ_REG,
                      RPMI_MSG_NORMAL_REQUEST, read_wrap,
                      ARRAY_SIZE(read_wrap));
    rpmi_expect_ack(qts, RPMI_SRVGRP_CPPC, RPMI_CPPC_SRV_READ_REG,
                    3 * sizeof(uint32_t));
    g_assert_cmphex(rpmi_response_word(qts, 0), ==, 0);
    g_assert_cmphex(rpmi_response_word(qts, 1), ==, 0);
    g_assert_cmphex(rpmi_response_word(qts, 2), ==, 0);

    qtest_system_reset(qts);
    rpmi_send_request(qts, RPMI_SRVGRP_CPPC, RPMI_CPPC_SRV_READ_REG,
                      RPMI_MSG_NORMAL_REQUEST, read_reference,
                      ARRAY_SIZE(read_reference));
    rpmi_expect_ack(qts, RPMI_SRVGRP_CPPC, RPMI_CPPC_SRV_READ_REG,
                    3 * sizeof(uint32_t));
    g_assert_cmphex(rpmi_response_word(qts, 0), ==, 0);
    reference_before = rpmi_response_word(qts, 1) |
                       ((uint64_t)rpmi_response_word(qts, 2) << 32);

    qtest_clock_step(qts, 1000000000LL);
    rpmi_send_request(qts, RPMI_SRVGRP_CPPC, RPMI_CPPC_SRV_READ_REG,
                      RPMI_MSG_NORMAL_REQUEST, read_reference,
                      ARRAY_SIZE(read_reference));
    rpmi_expect_ack(qts, RPMI_SRVGRP_CPPC, RPMI_CPPC_SRV_READ_REG,
                    3 * sizeof(uint32_t));
    g_assert_cmphex(rpmi_response_word(qts, 0), ==, 0);
    reference_after = rpmi_response_word(qts, 1) |
                      ((uint64_t)rpmi_response_word(qts, 2) << 32);
    g_assert_cmpuint(reference_after, >, reference_before);

    qtest_system_reset(qts);
    rpmi_send_request(qts, RPMI_SRVGRP_CPPC, RPMI_CPPC_SRV_READ_REG,
                      RPMI_MSG_NORMAL_REQUEST, read_delivered,
                      ARRAY_SIZE(read_delivered));
    rpmi_expect_ack(qts, RPMI_SRVGRP_CPPC, RPMI_CPPC_SRV_READ_REG,
                    3 * sizeof(uint32_t));
    g_assert_cmphex(rpmi_response_word(qts, 0), ==, 0);
    delivered_before = rpmi_response_word(qts, 1) |
                       ((uint64_t)rpmi_response_word(qts, 2) << 32);

    qtest_clock_step(qts, 1000000000LL);
    rpmi_send_request(qts, RPMI_SRVGRP_CPPC, RPMI_CPPC_SRV_READ_REG,
                      RPMI_MSG_NORMAL_REQUEST, read_delivered,
                      ARRAY_SIZE(read_delivered));
    rpmi_expect_ack(qts, RPMI_SRVGRP_CPPC, RPMI_CPPC_SRV_READ_REG,
                    3 * sizeof(uint32_t));
    g_assert_cmphex(rpmi_response_word(qts, 0), ==, 0);
    delivered_after = rpmi_response_word(qts, 1) |
                      ((uint64_t)rpmi_response_word(qts, 2) << 32);
    g_assert_cmpuint(delivered_after, >, delivered_before);

    qtest_writel(qts, RPMI_CPPC_FASTCHAN_BASE, 8);
    qtest_writel(qts, RPMI_DOORBELL_BASE, 1);
    qtest_clock_step(qts, 1000000000LL);
    rpmi_send_request(qts, RPMI_SRVGRP_CPPC, RPMI_CPPC_SRV_READ_REG,
                      RPMI_MSG_NORMAL_REQUEST, read_delivered,
                      ARRAY_SIZE(read_delivered));
    rpmi_expect_ack(qts, RPMI_SRVGRP_CPPC, RPMI_CPPC_SRV_READ_REG,
                    3 * sizeof(uint32_t));
    g_assert_cmphex(rpmi_response_word(qts, 0), ==, 0);
    delivered_after_lower = rpmi_response_u64(qts, 1);
    g_assert_cmpuint(delivered_after_lower, >, delivered_after);
    g_assert_cmpuint(delivered_after_lower - delivered_after, ==, 8);

    qtest_quit(qts);
}

static void test_rpmi_cppc_fast_channel_perf_update(void)
{
    QTestState *qts;
    uint64_t nominal_freq = 3000000000ULL;
    uint64_t highest_freq = 3200000000ULL;

    qts = rpmi_qtest_init(&virt_rpmi_machine, "");
    qtest_writel(qts, RPMI_CPPC_FASTCHAN_BASE, 33);
    qtest_writel(qts, RPMI_DOORBELL_BASE, 1);
    g_assert_cmphex(qtest_readq(qts, RPMI_CPPC_FASTCHAN_BASE +
                                RPMI_CPPC_FASTCHAN_FEEDBACK_OFFSET), ==,
                    nominal_freq);
    g_test_message(
        "RPMI_CPPC_FASTCHAN base=0x%016" PRIx64
        " request_offset=0x0 value=%u feedback_offset=0x%x feedback=%" PRIu64,
        (uint64_t)RPMI_CPPC_FASTCHAN_BASE, 33,
        RPMI_CPPC_FASTCHAN_FEEDBACK_OFFSET, nominal_freq);

    qtest_writel(qts, RPMI_CPPC_FASTCHAN_BASE, 32);
    qtest_writel(qts, RPMI_DOORBELL_BASE, 1);
    g_assert_cmphex(qtest_readq(qts, RPMI_CPPC_FASTCHAN_BASE +
                                RPMI_CPPC_FASTCHAN_FEEDBACK_OFFSET), ==,
                    highest_freq);
    g_test_message(
        "RPMI_CPPC_FASTCHAN base=0x%016" PRIx64
        " request_offset=0x0 value=%u feedback_offset=0x%x feedback=%" PRIu64,
        (uint64_t)RPMI_CPPC_FASTCHAN_BASE, 32,
        RPMI_CPPC_FASTCHAN_FEEDBACK_OFFSET, highest_freq);

    qtest_quit(qts);
}

static void test_rpmi_cppc_write_reg_denied(void)
{
    QTestState *qts;
    uint32_t write_desired_perf[] = { RPMI_CPPC_DESIRED_PERF, 0, 31, 0 };

    qts = rpmi_qtest_init(&virt_rpmi_machine, "");
    rpmi_send_request(qts, RPMI_SRVGRP_CPPC, RPMI_CPPC_SRV_WRITE_REG,
                      RPMI_MSG_NORMAL_REQUEST, write_desired_perf,
                      ARRAY_SIZE(write_desired_perf));
    rpmi_expect_ack(qts, RPMI_SRVGRP_CPPC, RPMI_CPPC_SRV_WRITE_REG,
                    sizeof(uint32_t));
    g_assert_cmphex(rpmi_response_word(qts, 0), ==, RPMI_ERR_DENIED);

    qtest_quit(qts);
}

static void test_rpmi_sysmsi_attrs(void)
{
    QTestState *qts;

    qts = rpmi_qtest_init(&virt_rpmi_machine, ",aia=aplic-imsic");
    rpmi_send_request(qts, RPMI_SRVGRP_SYSTEM_MSI,
                      RPMI_SYSMSI_SRV_GET_ATTRIBUTES,
                      RPMI_MSG_NORMAL_REQUEST, NULL, 0);

    rpmi_expect_ack(qts, RPMI_SRVGRP_SYSTEM_MSI,
                    RPMI_SYSMSI_SRV_GET_ATTRIBUTES, 4 * sizeof(uint32_t));
    g_assert_cmphex(rpmi_response_word(qts, 0), ==, 0);
    g_assert_cmphex(rpmi_response_word(qts, 1), ==,
                    RPMI_SYS_NUM_MSI);

    qtest_quit(qts);
}

static void test_rpmi_sysmsi_rejects_bad_addr(void)
{
    QTestState *qts;
    uint32_t request[] = { RPMI_SYS_MSI_SHUTDOWN_INDEX, 0, 0, 0x1234 };

    qts = rpmi_qtest_init(&virt_rpmi_machine, ",aia=aplic-imsic");
    rpmi_send_request(qts, RPMI_SRVGRP_SYSTEM_MSI,
                      RPMI_SYSMSI_SRV_SET_MSI_TARGET,
                      RPMI_MSG_NORMAL_REQUEST, request, ARRAY_SIZE(request));

    rpmi_expect_ack(qts, RPMI_SRVGRP_SYSTEM_MSI,
                    RPMI_SYSMSI_SRV_SET_MSI_TARGET, sizeof(uint32_t));
    g_assert_cmphex(rpmi_response_word(qts, 0), ==,
                    RPMI_ERR_INVALID_ADDR);

    qtest_quit(qts);
}

static void test_rpmi_sysmsi_msi_attrs_and_state(void)
{
    QTestState *qts;
    uint32_t msi_index = RPMI_SYS_MSI_SHUTDOWN_INDEX;
    uint32_t set_state[] = {
        RPMI_SYS_MSI_SHUTDOWN_INDEX, RPMI_SYSMSI_MSI_STATE_ENABLE
    };

    qts = rpmi_qtest_init(&virt_rpmi_machine, ",aia=aplic-imsic");
    rpmi_send_request(qts, RPMI_SRVGRP_SYSTEM_MSI,
                      RPMI_SYSMSI_SRV_GET_MSI_ATTRIBUTES,
                      RPMI_MSG_NORMAL_REQUEST, &msi_index, 1);
    rpmi_expect_ack(qts, RPMI_SRVGRP_SYSTEM_MSI,
                    RPMI_SYSMSI_SRV_GET_MSI_ATTRIBUTES,
                    7 * sizeof(uint32_t));
    g_assert_cmphex(rpmi_response_word(qts, 0), ==, 0);
    g_assert_cmphex(rpmi_response_word(qts, 1), ==, 0);
    char name[9];
    for (size_t i = 0; i < sizeof(name) - 1; i++) {
        name[i] = qtest_readb(qts, rpmi_response_base + 20 + i);
    }
    name[sizeof(name) - 1] = '\0';
    g_assert_cmpstr(name, ==, "shutdown");

    qtest_system_reset(qts);
    rpmi_send_request(qts, RPMI_SRVGRP_SYSTEM_MSI,
                      RPMI_SYSMSI_SRV_SET_MSI_STATE,
                      RPMI_MSG_NORMAL_REQUEST, set_state,
                      ARRAY_SIZE(set_state));
    rpmi_expect_ack(qts, RPMI_SRVGRP_SYSTEM_MSI,
                    RPMI_SYSMSI_SRV_SET_MSI_STATE, sizeof(uint32_t));
    g_assert_cmphex(rpmi_response_word(qts, 0), ==, 0);

    qtest_system_reset(qts);
    rpmi_send_request(qts, RPMI_SRVGRP_SYSTEM_MSI,
                      RPMI_SYSMSI_SRV_GET_MSI_STATE,
                      RPMI_MSG_NORMAL_REQUEST, &msi_index, 1);
    rpmi_expect_ack(qts, RPMI_SRVGRP_SYSTEM_MSI,
                    RPMI_SYSMSI_SRV_GET_MSI_STATE, 2 * sizeof(uint32_t));
    g_assert_cmphex(rpmi_response_word(qts, 0), ==, 0);
    g_assert_cmphex(rpmi_response_word(qts, 1), ==,
                    RPMI_SYSMSI_MSI_STATE_ENABLE);

    qtest_quit(qts);
}

static void rpmi_sysmsi_set_state(QTestState *qts, uint32_t msi_index,
                                  uint32_t state)
{
    uint32_t set_state[] = { msi_index, state };

    rpmi_send_request(qts, RPMI_SRVGRP_SYSTEM_MSI,
                      RPMI_SYSMSI_SRV_SET_MSI_STATE,
                      RPMI_MSG_NORMAL_REQUEST, set_state,
                      ARRAY_SIZE(set_state));
    rpmi_expect_ack(qts, RPMI_SRVGRP_SYSTEM_MSI,
                    RPMI_SYSMSI_SRV_SET_MSI_STATE, sizeof(uint32_t));
    g_assert_cmphex(rpmi_response_word(qts, 0), ==, 0);
}

static void rpmi_sysmsi_expect_state(QTestState *qts, uint32_t msi_index,
                                     uint32_t state)
{
    rpmi_send_request(qts, RPMI_SRVGRP_SYSTEM_MSI,
                      RPMI_SYSMSI_SRV_GET_MSI_STATE,
                      RPMI_MSG_NORMAL_REQUEST, &msi_index, 1);
    rpmi_expect_ack(qts, RPMI_SRVGRP_SYSTEM_MSI,
                    RPMI_SYSMSI_SRV_GET_MSI_STATE, 2 * sizeof(uint32_t));
    g_assert_cmphex(rpmi_response_word(qts, 0), ==, 0);
    g_assert_cmphex(rpmi_response_word(qts, 1), ==, state);
}

static void test_rpmi_sysmsi_powerdown_injects_pending(void)
{
    QTestState *qts;
    uint32_t msi_index = RPMI_SYS_MSI_SHUTDOWN_INDEX;

    qts = rpmi_qtest_init(&virt_rpmi_machine, ",aia=aplic-imsic");
    rpmi_sysmsi_set_state(qts, msi_index, RPMI_SYSMSI_MSI_STATE_ENABLE);

    qtest_qmp_assert_success(qts, "{ 'execute': 'system_powerdown' }");
    qtest_qmp_eventwait(qts, "POWERDOWN");

    rpmi_sysmsi_expect_state(qts, msi_index,
                             RPMI_SYSMSI_MSI_STATE_ENABLE |
                             RPMI_SYSMSI_MSI_STATE_PENDING);

    qtest_quit(qts);
}

static void test_rpmi_sysmsi_suspend_injects_pending(void)
{
    QTestState *qts;
    uint32_t msi_index = RPMI_SYS_MSI_SUSPEND_INDEX;
    uint32_t suspend_request[] = { 0, 0, 0x80000000, 0 };

    qts = rpmi_qtest_init(&virt_rpmi_machine, ",aia=aplic-imsic -smp 1");
    rpmi_sysmsi_set_state(qts, msi_index, RPMI_SYSMSI_MSI_STATE_ENABLE);
    rpmi_send_request(qts, RPMI_SRVGRP_SYSTEM_SUSPEND,
                      RPMI_SYSSUSP_SRV_SYSTEM_SUSPEND,
                      RPMI_MSG_NORMAL_REQUEST, suspend_request,
                      ARRAY_SIZE(suspend_request));
    rpmi_expect_ack(qts, RPMI_SRVGRP_SYSTEM_SUSPEND,
                    RPMI_SYSSUSP_SRV_SYSTEM_SUSPEND, sizeof(uint32_t));
    g_assert_cmphex(rpmi_response_word(qts, 0), ==, 0);
    qtest_qmp_eventwait(qts, "SUSPEND");
    qtest_qmp_assert_success(qts, "{ 'execute': 'system_wakeup' }");
    qtest_qmp_eventwait(qts, "WAKEUP");
    rpmi_sysmsi_expect_state(qts, msi_index,
                             RPMI_SYSMSI_MSI_STATE_ENABLE |
                             RPMI_SYSMSI_MSI_STATE_PENDING);

    qtest_quit(qts);
}

static void test_rpmi_sysmsi_target_roundtrip(void)
{
    QTestState *qts;
    uint32_t set_target[] = {
        RPMI_SYS_MSI_SHUTDOWN_INDEX, RPMI_IMSIC_S_BASE, 0, 0x1234
    };
    uint32_t get_target[] = { RPMI_SYS_MSI_SHUTDOWN_INDEX };

    qts = rpmi_qtest_init(&virt_rpmi_machine, ",aia=aplic-imsic");
    rpmi_send_request(qts, RPMI_SRVGRP_SYSTEM_MSI,
                      RPMI_SYSMSI_SRV_SET_MSI_TARGET,
                      RPMI_MSG_NORMAL_REQUEST, set_target,
                      ARRAY_SIZE(set_target));
    rpmi_expect_ack(qts, RPMI_SRVGRP_SYSTEM_MSI,
                    RPMI_SYSMSI_SRV_SET_MSI_TARGET, sizeof(uint32_t));
    g_assert_cmphex(rpmi_response_word(qts, 0), ==, 0);

    qtest_system_reset(qts);
    rpmi_send_request(qts, RPMI_SRVGRP_SYSTEM_MSI,
                      RPMI_SYSMSI_SRV_GET_MSI_TARGET,
                      RPMI_MSG_NORMAL_REQUEST, get_target,
                      ARRAY_SIZE(get_target));
    rpmi_expect_ack(qts, RPMI_SRVGRP_SYSTEM_MSI,
                    RPMI_SYSMSI_SRV_GET_MSI_TARGET, 4 * sizeof(uint32_t));
    g_assert_cmphex(rpmi_response_word(qts, 0), ==, 0);
    g_assert_cmphex(rpmi_response_word(qts, 1), ==,
                    RPMI_IMSIC_S_BASE);
    g_assert_cmphex(rpmi_response_word(qts, 2), ==, 0);
    g_assert_cmphex(rpmi_response_word(qts, 3), ==, 0x1234);

    qtest_quit(qts);
}

static void test_rpmi_clock_rates(void)
{
    QTestState *qts;
    uint32_t rate_query[] = { 0, 0 };
    uint32_t clock_id = 0;

    qts = rpmi_qtest_init(&virt_rpmi_machine, ",aia=aplic-imsic");
    rpmi_send_request(qts, RPMI_SRVGRP_CLOCK,
                      RPMI_CLK_SRV_GET_SUPPORTED_RATES,
                      RPMI_MSG_NORMAL_REQUEST, rate_query,
                      ARRAY_SIZE(rate_query));
    rpmi_expect_ack(qts, RPMI_SRVGRP_CLOCK,
                    RPMI_CLK_SRV_GET_SUPPORTED_RATES,
                    10 * sizeof(uint32_t));
    g_assert_cmphex(rpmi_response_word(qts, 0), ==, 0);
    g_assert_cmphex(rpmi_response_word(qts, 2), ==, 0);
    g_assert_cmphex(rpmi_response_word(qts, 3), ==, 3);
    g_assert_cmphex(rpmi_response_word(qts, 4), ==, 0x22222222);
    g_assert_cmphex(rpmi_response_word(qts, 5), ==, 0x11111111);

    qtest_system_reset(qts);
    rpmi_send_request(qts, RPMI_SRVGRP_CLOCK, RPMI_CLK_SRV_GET_RATE,
                      RPMI_MSG_NORMAL_REQUEST, &clock_id, 1);
    rpmi_expect_ack(qts, RPMI_SRVGRP_CLOCK, RPMI_CLK_SRV_GET_RATE,
                    3 * sizeof(uint32_t));
    g_assert_cmphex(rpmi_response_word(qts, 0), ==, 0);
    g_assert_cmphex(rpmi_response_word(qts, 1), ==, 0x22222222);
    g_assert_cmphex(rpmi_response_word(qts, 2), ==, 0x11111111);

    qtest_quit(qts);
}

static void test_rpmi_clock_commands(void)
{
    QTestState *qts;
    uint32_t clock_id = 0;
    uint32_t clock_config[] = { 2, 0 };

    qts = rpmi_qtest_init(&virt_rpmi_machine, ",aia=aplic-imsic");
    rpmi_send_request(qts, RPMI_SRVGRP_CLOCK, RPMI_CLK_SRV_GET_NUM_CLOCKS,
                      RPMI_MSG_NORMAL_REQUEST, NULL, 0);
    rpmi_expect_ack(qts, RPMI_SRVGRP_CLOCK, RPMI_CLK_SRV_GET_NUM_CLOCKS,
                    2 * sizeof(uint32_t));
    g_assert_cmphex(rpmi_response_word(qts, 0), ==, 0);
    g_assert_cmphex(rpmi_response_word(qts, 1), ==, VIRT_RPMI_CLOCK_COUNT);

    qtest_system_reset(qts);
    rpmi_send_request(qts, RPMI_SRVGRP_CLOCK, RPMI_CLK_SRV_GET_ATTRIBUTES,
                      RPMI_MSG_NORMAL_REQUEST, &clock_id, 1);
    rpmi_expect_ack(qts, RPMI_SRVGRP_CLOCK, RPMI_CLK_SRV_GET_ATTRIBUTES,
                    8 * sizeof(uint32_t));
    g_assert_cmphex(rpmi_response_word(qts, 0), ==, 0);
    g_assert_cmphex(rpmi_response_word(qts, 1), ==, 1);
    g_assert_cmphex(rpmi_response_word(qts, 2), ==, 3);
    g_assert_cmphex(rpmi_response_word(qts, 3), ==, 100);
    char name[7];
    for (size_t i = 0; i < sizeof(name) - 1; i++) {
        name[i] = qtest_readb(qts, rpmi_response_base + 24 + i);
    }
    name[sizeof(name) - 1] = '\0';
    g_assert_cmpstr(name, ==, "clock0");

    qtest_system_reset(qts);
    rpmi_send_request(qts, RPMI_SRVGRP_CLOCK, RPMI_CLK_SRV_SET_CONFIG,
                      RPMI_MSG_NORMAL_REQUEST, clock_config,
                      ARRAY_SIZE(clock_config));
    rpmi_expect_ack(qts, RPMI_SRVGRP_CLOCK, RPMI_CLK_SRV_SET_CONFIG,
                    sizeof(uint32_t));
    g_assert_cmphex(rpmi_response_word(qts, 0), ==, 0);

    rpmi_send_request(qts, RPMI_SRVGRP_CLOCK, RPMI_CLK_SRV_GET_CONFIG,
                      RPMI_MSG_NORMAL_REQUEST, clock_config, 1);
    rpmi_expect_ack(qts, RPMI_SRVGRP_CLOCK, RPMI_CLK_SRV_GET_CONFIG,
                    2 * sizeof(uint32_t));
    g_assert_cmphex(rpmi_response_word(qts, 0), ==, 0);
    g_assert_cmphex(rpmi_response_word(qts, 1), ==, 0);

    uint32_t bad_rate[] = { 0, 0, 0, 0 };
    rpmi_send_request(qts, RPMI_SRVGRP_CLOCK, RPMI_CLK_SRV_SET_RATE,
                      RPMI_MSG_NORMAL_REQUEST, bad_rate,
                      ARRAY_SIZE(bad_rate));
    rpmi_expect_ack(qts, RPMI_SRVGRP_CLOCK, RPMI_CLK_SRV_SET_RATE,
                    sizeof(uint32_t));
    g_assert_cmphex(rpmi_response_word(qts, 0), ==,
                    RPMI_ERR_INVALID_PARAM);

    uint32_t invalid_clock_config[] = { VIRT_RPMI_CLOCK_COUNT, 1 };
    rpmi_send_request(qts, RPMI_SRVGRP_CLOCK, RPMI_CLK_SRV_SET_CONFIG,
                      RPMI_MSG_NORMAL_REQUEST, invalid_clock_config,
                      ARRAY_SIZE(invalid_clock_config));
    rpmi_expect_ack(qts, RPMI_SRVGRP_CLOCK, RPMI_CLK_SRV_SET_CONFIG,
                    sizeof(uint32_t));
    g_assert_cmphex(rpmi_response_word(qts, 0), ==,
                    RPMI_ERR_INVALID_PARAM);

    qtest_quit(qts);
}

static void test_rpmi_clock_down_rate_margin(void)
{
    QTestState *qts;
    uint32_t clock_id = 0;
    uint32_t within_margin[] = {
        clock_id, RPMI_CLK_RATE_MATCH_ROUND_DOWN, 0x22222122, 0x11111111
    };
    uint32_t outside_margin[] = {
        clock_id, RPMI_CLK_RATE_MATCH_ROUND_DOWN, 0x22222121, 0x11111111
    };
    uint32_t round_up[] = {
        clock_id, RPMI_CLK_RATE_MATCH_ROUND_UP, 0x33333333, 0x22222222
    };
    uint32_t above_max[] = {
        clock_id, RPMI_CLK_RATE_MATCH_ROUND_UP, 0xcccccccd, 0xbbbbbbbb
    };
    uint32_t parent_rate[] = {
        1, RPMI_CLK_RATE_MATCH_ROUND_DOWN, 0xaaaaaaaa, 0x99999999
    };
    uint32_t child_clock_id = 3;
    uint64_t child_rate;

    qts = rpmi_qtest_init(&virt_rpmi_machine, ",aia=aplic-imsic");
    rpmi_send_request(qts, RPMI_SRVGRP_CLOCK, RPMI_CLK_SRV_SET_RATE,
                      RPMI_MSG_NORMAL_REQUEST, within_margin,
                      ARRAY_SIZE(within_margin));
    rpmi_expect_ack(qts, RPMI_SRVGRP_CLOCK, RPMI_CLK_SRV_SET_RATE,
                    sizeof(uint32_t));
    g_assert_cmphex(rpmi_response_word(qts, 0), ==, 0);

    rpmi_send_request(qts, RPMI_SRVGRP_CLOCK, RPMI_CLK_SRV_GET_RATE,
                      RPMI_MSG_NORMAL_REQUEST, &clock_id, 1);
    rpmi_expect_ack(qts, RPMI_SRVGRP_CLOCK, RPMI_CLK_SRV_GET_RATE,
                    3 * sizeof(uint32_t));
    g_assert_cmphex(rpmi_response_word(qts, 0), ==, 0);
    g_assert_cmphex(rpmi_response_word(qts, 1), ==, 0x22222222);
    g_assert_cmphex(rpmi_response_word(qts, 2), ==, 0x11111111);

    rpmi_send_request(qts, RPMI_SRVGRP_CLOCK, RPMI_CLK_SRV_SET_RATE,
                      RPMI_MSG_NORMAL_REQUEST, outside_margin,
                      ARRAY_SIZE(outside_margin));
    rpmi_expect_ack(qts, RPMI_SRVGRP_CLOCK, RPMI_CLK_SRV_SET_RATE,
                    sizeof(uint32_t));
    g_assert_cmphex(rpmi_response_word(qts, 0), ==, RPMI_ERR_INVALID_PARAM);

    rpmi_send_request(qts, RPMI_SRVGRP_CLOCK, RPMI_CLK_SRV_GET_RATE,
                      RPMI_MSG_NORMAL_REQUEST, &clock_id, 1);
    rpmi_expect_ack(qts, RPMI_SRVGRP_CLOCK, RPMI_CLK_SRV_GET_RATE,
                    3 * sizeof(uint32_t));
    g_assert_cmphex(rpmi_response_word(qts, 0), ==, 0);
    g_assert_cmphex(rpmi_response_word(qts, 1), ==, 0x22222222);
    g_assert_cmphex(rpmi_response_word(qts, 2), ==, 0x11111111);

    rpmi_send_request(qts, RPMI_SRVGRP_CLOCK, RPMI_CLK_SRV_SET_RATE,
                      RPMI_MSG_NORMAL_REQUEST, round_up,
                      ARRAY_SIZE(round_up));
    rpmi_expect_ack(qts, RPMI_SRVGRP_CLOCK, RPMI_CLK_SRV_SET_RATE,
                    sizeof(uint32_t));
    g_assert_cmphex(rpmi_response_word(qts, 0), ==, 0);

    rpmi_send_request(qts, RPMI_SRVGRP_CLOCK, RPMI_CLK_SRV_GET_RATE,
                      RPMI_MSG_NORMAL_REQUEST, &clock_id, 1);
    rpmi_expect_ack(qts, RPMI_SRVGRP_CLOCK, RPMI_CLK_SRV_GET_RATE,
                    3 * sizeof(uint32_t));
    g_assert_cmphex(rpmi_response_word(qts, 0), ==, 0);
    g_assert_cmphex(rpmi_response_word(qts, 1), ==, 0x44444444);
    g_assert_cmphex(rpmi_response_word(qts, 2), ==, 0x33333333);

    rpmi_send_request(qts, RPMI_SRVGRP_CLOCK, RPMI_CLK_SRV_SET_RATE,
                      RPMI_MSG_NORMAL_REQUEST, above_max,
                      ARRAY_SIZE(above_max));
    rpmi_expect_ack(qts, RPMI_SRVGRP_CLOCK, RPMI_CLK_SRV_SET_RATE,
                    sizeof(uint32_t));
    g_assert_cmphex(rpmi_response_word(qts, 0), ==, RPMI_ERR_INVALID_PARAM);

    rpmi_send_request(qts, RPMI_SRVGRP_CLOCK, RPMI_CLK_SRV_SET_RATE,
                      RPMI_MSG_NORMAL_REQUEST, parent_rate,
                      ARRAY_SIZE(parent_rate));
    rpmi_expect_ack(qts, RPMI_SRVGRP_CLOCK, RPMI_CLK_SRV_SET_RATE,
                    sizeof(uint32_t));
    g_assert_cmphex(rpmi_response_word(qts, 0), ==, 0);

    rpmi_send_request(qts, RPMI_SRVGRP_CLOCK, RPMI_CLK_SRV_GET_RATE,
                      RPMI_MSG_NORMAL_REQUEST, &child_clock_id, 1);
    rpmi_expect_ack(qts, RPMI_SRVGRP_CLOCK, RPMI_CLK_SRV_GET_RATE,
                    3 * sizeof(uint32_t));
    g_assert_cmphex(rpmi_response_word(qts, 0), ==, 0);
    child_rate = rpmi_response_u64(qts, 1);
    g_assert_cmpuint(child_rate, !=, 0);
    g_assert_true(child_rate == 0x1111111122222222ULL ||
                  child_rate == 0x2222222233333333ULL ||
                  child_rate == 0x3333333344444444ULL ||
                  child_rate == 0x4444444455555555ULL ||
                  child_rate == 0x5555555566666666ULL ||
                  child_rate == 0x6666666677777777ULL);

    qtest_quit(qts);
}

typedef struct RpmiTestGuid {
    uint32_t data1;
    uint16_t data2;
    uint16_t data3;
    uint8_t data4[8];
} RpmiTestGuid;

static const RpmiTestGuid rpmi_mm_var_protocol_guid = {
    0xed32d533, 0x99e6, 0x4209,
    { 0x9c, 0xc0, 0x2d, 0x72, 0xcd, 0xd9, 0x98, 0xa7 }
};

static const RpmiTestGuid rpmi_mm_test_vendor_guid = {
    0x12345678, 0x9abc, 0xdef0,
    { 0x12, 0x34, 0x56, 0x78, 0x9a, 0xbc, 0xde, 0xf0 }
};

static void rpmi_mm_write_guid(QTestState *qts, uint64_t addr,
                                const RpmiTestGuid *guid)
{
    qtest_writel(qts, addr, guid->data1);
    qtest_writew(qts, addr + 4, guid->data2);
    qtest_writew(qts, addr + 6, guid->data3);
    for (size_t i = 0; i < sizeof(guid->data4); i++) {
        qtest_writeb(qts, addr + 8 + i, guid->data4[i]);
    }
}

static void rpmi_mm_expect_guid(QTestState *qts, uint64_t addr,
                                const RpmiTestGuid *guid)
{
    g_assert_cmphex(qtest_readl(qts, addr), ==, guid->data1);
    g_assert_cmphex(qtest_readw(qts, addr + 4), ==, guid->data2);
    g_assert_cmphex(qtest_readw(qts, addr + 6), ==, guid->data3);
    for (size_t i = 0; i < sizeof(guid->data4); i++) {
        g_assert_cmphex(qtest_readb(qts, addr + 8 + i), ==,
                        guid->data4[i]);
    }
}

static uint64_t rpmi_mm_write_name(QTestState *qts, uint64_t addr,
                                   const char *name)
{
    size_t len = strlen(name);

    for (size_t i = 0; i < len; i++) {
        qtest_writew(qts, addr + i * sizeof(uint16_t), name[i]);
    }
    qtest_writew(qts, addr + len * sizeof(uint16_t), 0);

    return (len + 1) * sizeof(uint16_t);
}

static void rpmi_mm_expect_name(QTestState *qts, uint64_t addr,
                                const char *name)
{
    size_t len = strlen(name);

    for (size_t i = 0; i < len; i++) {
        g_assert_cmphex(qtest_readw(qts, addr + i * sizeof(uint16_t)), ==,
                        name[i]);
    }
    g_assert_cmphex(qtest_readw(qts, addr + len * sizeof(uint16_t)), ==, 0);
}

static uint64_t rpmi_mm_write_access(QTestState *qts, uint64_t function,
                                     const char *name, uint64_t datasize,
                                     uint32_t attr, const uint8_t *value)
{
    uint64_t payload_base = RPMI_MM_INPUT_BASE + MM_EFI_COMM_HEADER_SIZE +
                            EFI_VAR_COMM_HEADER_SIZE;
    uint64_t name_base = payload_base + EFI_VAR_ACCESS_NAME_OFFSET;
    uint64_t namesize;
    uint64_t msg_len;

    qtest_memset(qts, RPMI_MM_INPUT_BASE, 0, RPMI_MM_BUFFER_SIZE);
    qtest_memset(qts, RPMI_MM_OUTPUT_BASE, 0, RPMI_MM_BUFFER_SIZE);

    rpmi_mm_write_guid(qts, RPMI_MM_INPUT_BASE, &rpmi_mm_var_protocol_guid);
    qtest_writeq(qts, RPMI_MM_INPUT_BASE + 16, 0);
    qtest_writeq(qts, RPMI_MM_INPUT_BASE + MM_EFI_COMM_HEADER_SIZE,
                 function);
    qtest_writeq(qts, RPMI_MM_INPUT_BASE + MM_EFI_COMM_HEADER_SIZE + 8, 0);
    rpmi_mm_write_guid(qts, payload_base, &rpmi_mm_test_vendor_guid);
    qtest_writeq(qts, payload_base + 16, datasize);
    namesize = rpmi_mm_write_name(qts, name_base, name);
    qtest_writeq(qts, payload_base + 24, namesize);
    qtest_writel(qts, payload_base + 32, attr);
    if (value) {
        qtest_memwrite(qts, name_base + namesize, value, datasize);
    }

    msg_len = EFI_VAR_COMM_HEADER_SIZE + EFI_VAR_ACCESS_NAME_OFFSET +
              namesize + datasize;
    qtest_writeq(qts, RPMI_MM_INPUT_BASE + 16, msg_len);

    return MM_EFI_COMM_HEADER_SIZE + msg_len;
}

static uint64_t rpmi_mm_write_get_next(QTestState *qts, const char *name,
                                       uint64_t namesize)
{
    uint64_t payload_base = RPMI_MM_INPUT_BASE + MM_EFI_COMM_HEADER_SIZE +
                            EFI_VAR_COMM_HEADER_SIZE;
    uint64_t name_base = payload_base + EFI_VAR_NEXT_NAME_OFFSET;
    uint64_t msg_len;

    qtest_memset(qts, RPMI_MM_INPUT_BASE, 0, RPMI_MM_BUFFER_SIZE);
    qtest_memset(qts, RPMI_MM_OUTPUT_BASE, 0, RPMI_MM_BUFFER_SIZE);

    rpmi_mm_write_guid(qts, RPMI_MM_INPUT_BASE, &rpmi_mm_var_protocol_guid);
    qtest_writeq(qts, RPMI_MM_INPUT_BASE + MM_EFI_COMM_HEADER_SIZE,
                 EFI_VAR_FN_GET_NEXT_VARIABLE_NAME);
    qtest_writeq(qts, RPMI_MM_INPUT_BASE + MM_EFI_COMM_HEADER_SIZE + 8, 0);
    if (name[0]) {
        rpmi_mm_write_guid(qts, payload_base, &rpmi_mm_test_vendor_guid);
        rpmi_mm_write_name(qts, name_base, name);
    }
    qtest_writeq(qts, payload_base + 16, namesize);

    msg_len = EFI_VAR_COMM_HEADER_SIZE + EFI_VAR_NEXT_NAME_OFFSET + namesize;
    qtest_writeq(qts, RPMI_MM_INPUT_BASE + 16, msg_len);

    return MM_EFI_COMM_HEADER_SIZE + msg_len;
}

static void rpmi_mm_send_communicate(QTestState *qts, uint64_t input_len)
{
    uint32_t request[] = {
        RPMI_MM_INPUT_OFFSET, input_len, RPMI_MM_OUTPUT_OFFSET,
        RPMI_MM_BUFFER_SIZE,
    };

    rpmi_send_request(qts, RPMI_SRVGRP_MANAGEMENT_MODE,
                      RPMI_MM_SRV_COMMUNICATE, RPMI_MSG_NORMAL_REQUEST,
                      request, ARRAY_SIZE(request));
    rpmi_expect_ack(qts, RPMI_SRVGRP_MANAGEMENT_MODE,
                    RPMI_MM_SRV_COMMUNICATE, 2 * sizeof(uint32_t));
    g_assert_cmphex(rpmi_response_word(qts, 0), ==, 0);
    g_test_message(
        "RPMI_MM_COMMUNICATE input=0x%016" PRIx64 " input_len=%" PRIu64
        " output=0x%016" PRIx64 " output_len=0x%x efi_status=0x%016" PRIx64,
        (uint64_t)RPMI_MM_INPUT_BASE, input_len,
        (uint64_t)RPMI_MM_OUTPUT_BASE, RPMI_MM_BUFFER_SIZE,
        qtest_readq(qts, RPMI_MM_OUTPUT_BASE + MM_EFI_COMM_HEADER_SIZE + 8));
}

static uint64_t rpmi_mm_return_status(QTestState *qts)
{
    return qtest_readq(qts, RPMI_MM_OUTPUT_BASE + MM_EFI_COMM_HEADER_SIZE + 8);
}

static void rpmi_mm_create_flash(const char *path)
{
    int fd = g_open(path, O_CREAT | O_RDWR, 0600);

    g_assert_cmpint(fd, >=, 0);
    g_assert_cmpint(ftruncate(fd, VIRT_RPMI_PFLASH_SIZE), ==, 0);
    g_assert_cmpint(close(fd), ==, 0);
}

static uint32_t rpmi_mm_read_flash_magic(const char *path)
{
    uint32_t magic;
    int fd = g_open(path, O_RDONLY, 0);

    g_assert_cmpint(fd, >=, 0);
    g_assert_cmpint(pread(fd, &magic, sizeof(magic),
                         VIRT_RPMI_MM_PFLASH_STORE_OFFSET), ==,
                    sizeof(magic));
    g_assert_cmpint(close(fd), ==, 0);
    return GUINT32_FROM_LE(magic);
}

static void rpmi_mm_write_bad_flash_magic(const char *path)
{
    static const char bad_magic[] = "bad-flash";
    int fd = g_open(path, O_WRONLY, 0);

    g_assert_cmpint(fd, >=, 0);
    g_assert_cmpint(pwrite(fd, bad_magic, sizeof(bad_magic),
                          VIRT_RPMI_MM_PFLASH_STORE_OFFSET), ==,
                    sizeof(bad_magic));
    g_assert_cmpint(close(fd), ==, 0);
}

static void rpmi_test_mm_variable_roundtrip(
    const RiscvRpmiQTestMachine *machine)
{
    QTestState *qts;
    static const uint8_t value[] = { 0xde, 0xad, 0xbe, 0xef };
    uint32_t attr = EFI_VARIABLE_NON_VOLATILE |
                    EFI_VARIABLE_BOOTSERVICE_ACCESS |
                    EFI_VARIABLE_RUNTIME_ACCESS;
    uint64_t input_len;
    uint64_t payload_base = RPMI_MM_OUTPUT_BASE + MM_EFI_COMM_HEADER_SIZE +
                            EFI_VAR_COMM_HEADER_SIZE;
    uint64_t name_base = payload_base + EFI_VAR_ACCESS_NAME_OFFSET;
    uint64_t namesize = (strlen("TestVar") + 1) * sizeof(uint16_t);

    qts = rpmi_qtest_init(machine, "");
    input_len = rpmi_mm_write_access(qts, EFI_VAR_FN_SET_VARIABLE,
                                     "TestVar", sizeof(value), attr, value);
    rpmi_mm_send_communicate(qts, input_len);
    g_assert_cmphex(rpmi_mm_return_status(qts), ==, EFI_SUCCESS);

    qtest_system_reset(qts);
    input_len = rpmi_mm_write_access(qts, EFI_VAR_FN_GET_VARIABLE,
                                     "TestVar", 0, 0, NULL);
    rpmi_mm_send_communicate(qts, input_len);
    g_assert_cmphex(rpmi_mm_return_status(qts), ==, EFI_BUFFER_TOO_SMALL);
    g_assert_cmphex(qtest_readq(qts, payload_base + 16), ==, sizeof(value));
    g_assert_cmphex(qtest_readl(qts, payload_base + 32), ==, attr);

    qtest_system_reset(qts);
    input_len = rpmi_mm_write_access(qts, EFI_VAR_FN_GET_VARIABLE,
                                     "TestVar", sizeof(value), 0, NULL);
    rpmi_mm_send_communicate(qts, input_len);
    g_assert_cmphex(rpmi_mm_return_status(qts), ==, EFI_SUCCESS);
    g_assert_cmphex(qtest_readq(qts, payload_base + 16), ==, sizeof(value));
    g_assert_cmphex(qtest_readl(qts, payload_base + 32), ==, attr);
    for (size_t i = 0; i < sizeof(value); i++) {
        g_assert_cmphex(qtest_readb(qts, name_base + namesize + i), ==,
                        value[i]);
    }

    input_len = rpmi_mm_write_get_next(qts, "", 64);
    rpmi_mm_send_communicate(qts, input_len);
    g_assert_cmphex(rpmi_mm_return_status(qts), ==, EFI_SUCCESS);
    payload_base = RPMI_MM_OUTPUT_BASE + MM_EFI_COMM_HEADER_SIZE +
                   EFI_VAR_COMM_HEADER_SIZE;
    name_base = payload_base + EFI_VAR_NEXT_NAME_OFFSET;
    rpmi_mm_expect_guid(qts, payload_base, &rpmi_mm_test_vendor_guid);
    g_assert_cmphex(qtest_readq(qts, payload_base + 16), ==, namesize);
    rpmi_mm_expect_name(qts, name_base, "TestVar");

    input_len = rpmi_mm_write_access(qts, EFI_VAR_FN_SET_VARIABLE,
                                     "TestVar", 0, attr, NULL);
    rpmi_mm_send_communicate(qts, input_len);
    g_assert_cmphex(rpmi_mm_return_status(qts), ==, EFI_SUCCESS);

    qtest_system_reset(qts);
    input_len = rpmi_mm_write_access(qts, EFI_VAR_FN_GET_VARIABLE,
                                     "TestVar", sizeof(value), 0, NULL);
    rpmi_mm_send_communicate(qts, input_len);
    g_assert_cmphex(rpmi_mm_return_status(qts), ==, EFI_NOT_FOUND);

    qtest_quit(qts);
}

static void test_rpmi_mm_variable_roundtrip(void)
{
    rpmi_test_mm_variable_roundtrip(&virt_rpmi_machine);
}

static void test_rpmi_rvserver_ref_mm_variable_roundtrip(void)
{
    rpmi_test_mm_variable_roundtrip(&rvserver_ref_rpmi_machine);
}

static void rpmi_test_mm_process_restart_persistence(
    const RiscvRpmiQTestMachine *machine)
{
    QTestState *qts;
    g_autofree char *tmpdir = g_dir_make_tmp("qemu-rpmi-mm-XXXXXX", NULL);
    g_autofree char *store = g_build_filename(tmpdir, "vars.fd", NULL);
    g_autofree char *quoted_store = NULL;
    g_autofree char *extra_args = NULL;
    static const uint8_t value[] = { 0xca, 0xfe, 0xba, 0xbe };
    uint32_t attr = EFI_VARIABLE_NON_VOLATILE |
                    EFI_VARIABLE_BOOTSERVICE_ACCESS |
                    EFI_VARIABLE_RUNTIME_ACCESS;
    uint64_t input_len;
    uint64_t payload_base = RPMI_MM_OUTPUT_BASE + MM_EFI_COMM_HEADER_SIZE +
                            EFI_VAR_COMM_HEADER_SIZE;
    uint64_t name_base = payload_base + EFI_VAR_ACCESS_NAME_OFFSET;
    uint64_t namesize = (strlen("PersistVar") + 1) * sizeof(uint16_t);

    g_assert_nonnull(tmpdir);
    rpmi_mm_create_flash(store);
    quoted_store = g_shell_quote(store);
    extra_args = g_strdup_printf(" -drive if=pflash,unit=1,format=raw,file=%s",
                                 quoted_store);

    qts = rpmi_qtest_init(machine, extra_args);
    input_len = rpmi_mm_write_access(qts, EFI_VAR_FN_SET_VARIABLE,
                                     "PersistVar", sizeof(value), attr,
                                     value);
    rpmi_mm_send_communicate(qts, input_len);
    g_assert_cmphex(rpmi_mm_return_status(qts), ==, EFI_SUCCESS);
    qtest_quit(qts);
    g_assert_cmphex(rpmi_mm_read_flash_magic(store), ==,
                    VIRT_RPMI_MM_FLASH_MAGIC);

    qts = rpmi_qtest_init(machine, extra_args);
    input_len = rpmi_mm_write_access(qts, EFI_VAR_FN_GET_VARIABLE,
                                     "PersistVar", sizeof(value), 0, NULL);
    rpmi_mm_send_communicate(qts, input_len);
    g_assert_cmphex(rpmi_mm_return_status(qts), ==, EFI_SUCCESS);
    g_assert_cmphex(qtest_readq(qts, payload_base + 16), ==, sizeof(value));
    g_assert_cmphex(qtest_readl(qts, payload_base + 32), ==, attr);
    for (size_t i = 0; i < sizeof(value); i++) {
        g_assert_cmphex(qtest_readb(qts, name_base + namesize + i), ==,
                        value[i]);
    }
    qtest_quit(qts);

    g_assert_cmpint(g_remove(store), ==, 0);
    g_assert_cmpint(g_rmdir(tmpdir), ==, 0);
}

static void test_rpmi_mm_process_restart_persistence(void)
{
    rpmi_test_mm_process_restart_persistence(&virt_rpmi_machine);
}

static void test_rpmi_rvserver_ref_mm_process_restart_persistence(void)
{
    rpmi_test_mm_process_restart_persistence(&rvserver_ref_rpmi_machine);
}

static void test_rpmi_mm_rejects_bad_range(void)
{
    QTestState *qts;
    uint32_t request[] = {
        VIRT_RPMI_SHMEM_SIZE - 1, MM_EFI_COMM_HEADER_SIZE,
        RPMI_MM_OUTPUT_OFFSET, RPMI_MM_BUFFER_SIZE,
    };

    qts = rpmi_qtest_init(&virt_rpmi_machine, "");
    rpmi_send_request(qts, RPMI_SRVGRP_MANAGEMENT_MODE,
                      RPMI_MM_SRV_COMMUNICATE, RPMI_MSG_NORMAL_REQUEST,
                      request, ARRAY_SIZE(request));
    rpmi_expect_ack(qts, RPMI_SRVGRP_MANAGEMENT_MODE,
                    RPMI_MM_SRV_COMMUNICATE, 2 * sizeof(uint32_t));
    g_assert_cmphex(rpmi_response_word(qts, 0), ==, RPMI_ERR_BAD_RANGE);
    g_assert_cmphex(rpmi_response_word(qts, 1), ==, 0);

    qtest_quit(qts);
}


static void test_rpmi_mm_rejects_bad_flash(void)
{
    g_autofree char *store = NULL;
    g_autofree char *quoted_store = NULL;
    g_autofree char *args = NULL;
    char tmpdir[] = "/tmp/rpmi-mm-flash-bad-XXXXXX";

    g_assert_nonnull(g_mkdtemp(tmpdir));
    store = g_build_filename(tmpdir, "vars.fd", NULL);
    rpmi_mm_create_flash(store);
    rpmi_mm_write_bad_flash_magic(store);

    quoted_store = g_shell_quote(store);
    args = g_strdup_printf("-machine virt,rpmi=on "
                           "-drive if=pflash,unit=1,format=raw,file=%s "
                           "-display none -S", quoted_store);
    rpmi_expect_qemu_failure(args, "RPMI MM flash has invalid magic");

    g_assert_cmpint(g_remove(store), ==, 0);
    g_assert_cmpint(g_rmdir(tmpdir), ==, 0);
}

static void test_rpmi_logging_log_data(void)
{
    QTestState *qts;
    uint32_t log_data[] = { 1, 3, 0x11223344, 0x55667788, 0x99aabbcc };

    qts = rpmi_qtest_init(&virt_rpmi_machine, "");
    rpmi_send_request(qts, RPMI_SRVGRP_LOGGING,
                      RPMI_LOGGING_SRV_LOG_DATA,
                      RPMI_MSG_NORMAL_REQUEST, log_data,
                      ARRAY_SIZE(log_data));
    rpmi_expect_ack(qts, RPMI_SRVGRP_LOGGING,
                    RPMI_LOGGING_SRV_LOG_DATA, sizeof(uint32_t));
    g_assert_cmphex(rpmi_response_word(qts, 0), ==, 0);

    qtest_quit(qts);
}

static void test_rpmi_mm_attrs(void)
{
    QTestState *qts;

    qts = qtest_init("-machine virt,rpmi=on");
    rpmi_send_request(qts, RPMI_SRVGRP_MANAGEMENT_MODE,
                      RPMI_MM_SRV_GET_ATTRIBUTES,
                      RPMI_MSG_NORMAL_REQUEST, NULL, 0);
    rpmi_expect_ack(qts, RPMI_SRVGRP_MANAGEMENT_MODE,
                    RPMI_MM_SRV_GET_ATTRIBUTES, 5 * sizeof(uint32_t));
    g_assert_cmphex(rpmi_response_word(qts, 0), ==, 0);
    g_assert_cmphex(rpmi_response_word(qts, 1), ==, VIRT_RPMI_MM_VERSION);
    g_assert_cmphex(rpmi_response_word(qts, 2), ==, RPMI_SHMEM_BASE);
    g_assert_cmphex(rpmi_response_word(qts, 3), ==, 0);
    g_assert_cmphex(rpmi_response_word(qts, 4), ==, VIRT_RPMI_SHMEM_SIZE);

    qtest_quit(qts);
}

int main(int argc, char **argv)
{
    g_test_init(&argc, &argv, NULL);

    if (qtest_has_machine("virt")) {
        if (qtest_has_accel("tcg")) {
            qtest_add_func("/riscv/rpmi/syssusp/active-isa-alignment",
                           test_rpmi_syssusp_active_isa_alignment);
        }
        qtest_add_func("/riscv/rpmi/syssusp/resume-address",
                       test_rpmi_syssusp_resume_address);
        qtest_add_func("/riscv/rpmi/fdt/service-nodes",
                       test_rpmi_virt_fdt_service_nodes);
        qtest_add_func("/riscv/rpmi/fdt/without-imsic",
                       test_rpmi_virt_fdt_without_imsic);
        qtest_add_func("/riscv/rpmi/machine/realize-off",
                       test_rpmi_machine_realize_off);
        qtest_add_func("/riscv/rpmi/machine/rejects-too-many-harts",
                       test_rpmi_machine_rejects_too_many_harts);
        qtest_add_func("/riscv/rpmi/base/platform-info",
                       test_rpmi_base_platform_info);
        qtest_add_func("/riscv/rpmi/base/probe-service-groups",
                       test_rpmi_base_probe_service_groups);
        qtest_add_func("/riscv/rpmi/base/probe-sysmsi-without-imsic",
                       test_rpmi_base_probe_sysmsi_without_imsic);
        qtest_add_func("/riscv/rpmi/sysreset/attrs",
                       test_rpmi_sysreset_attrs);
        qtest_add_func("/riscv/rpmi/sysreset/shutdown",
                       test_rpmi_sysreset_shutdown);
        qtest_add_func("/riscv/rpmi/sysreset/cold-reboot",
                       test_rpmi_sysreset_cold_reboot);
        qtest_add_func("/riscv/rpmi/sysreset/invalid-type",
                       test_rpmi_sysreset_invalid_type);
        qtest_add_func("/riscv/rpmi/reset/clears-transport",
                       test_rpmi_reset_clears_transport);
        qtest_add_func("/riscv/rpmi/negative/doorbell-invalid-access",
                       test_rpmi_doorbell_invalid_access);
        qtest_add_func("/riscv/rpmi/negative/doorbell-unsupported-values",
                       test_rpmi_doorbell_unsupported_values);
        qtest_add_func("/riscv/rpmi/negative/queue-bounds",
                       test_rpmi_queue_bounds);
        qtest_add_func("/riscv/rpmi/reset/repeated-after-traffic",
                       test_rpmi_repeated_reset_after_traffic);
        qtest_add_func("/riscv/rpmi/migration/blocked",
                       test_rpmi_migration_blocked);
        qtest_add_func("/riscv/rpmi/hsm/hart-list",
                       test_rpmi_hsm_hart_list);
        qtest_add_func("/riscv/rpmi/hsm/multi-socket-hart-list",
                       test_rpmi_hsm_multi_socket_hart_list);
        qtest_add_func("/riscv/rpmi/hsm/hart-status",
                       test_rpmi_hsm_hart_status);
        qtest_add_func("/riscv/rpmi/hsm/hart-control",
                       test_rpmi_hsm_hart_control);
        qtest_add_func("/riscv/rpmi/syssusp/attrs-and-suspend",
                       test_rpmi_syssusp_attrs_and_suspend);
        qtest_add_func("/riscv/rpmi/cppc/hart-list",
                       test_rpmi_cppc_hart_list);
        qtest_add_func("/riscv/rpmi/cppc/read-nominal-perf",
                       test_rpmi_cppc_read_nominal_perf);
        qtest_add_func("/riscv/rpmi/cppc/invalid-hart",
                       test_rpmi_cppc_invalid_hart);
        qtest_add_func("/riscv/rpmi/cppc/fast-channel-region",
                       test_rpmi_cppc_fast_channel_region);
        qtest_add_func("/riscv/rpmi/cppc/fast-channel-offset",
                       test_rpmi_cppc_fast_channel_offset);
        qtest_add_func("/riscv/rpmi/cppc/counters-and-depth",
                       test_rpmi_cppc_counters_and_depth);
        qtest_add_func("/riscv/rpmi/cppc/fast-channel-perf-update",
                       test_rpmi_cppc_fast_channel_perf_update);
        qtest_add_func("/riscv/rpmi/cppc/write-reg-denied",
                       test_rpmi_cppc_write_reg_denied);
        qtest_add_func("/riscv/rpmi/sysmsi/attrs",
                       test_rpmi_sysmsi_attrs);
        qtest_add_func("/riscv/rpmi/sysmsi/rejects-bad-addr",
                       test_rpmi_sysmsi_rejects_bad_addr);
        qtest_add_func("/riscv/rpmi/sysmsi/msi-attrs-and-state",
                       test_rpmi_sysmsi_msi_attrs_and_state);
        qtest_add_func("/riscv/rpmi/sysmsi/powerdown-injects-pending",
                       test_rpmi_sysmsi_powerdown_injects_pending);
        qtest_add_func("/riscv/rpmi/sysmsi/suspend-injects-pending",
                       test_rpmi_sysmsi_suspend_injects_pending);
        qtest_add_func("/riscv/rpmi/sysmsi/target-roundtrip",
                       test_rpmi_sysmsi_target_roundtrip);
        qtest_add_func("/riscv/rpmi/clock/commands",
                       test_rpmi_clock_commands);
        qtest_add_func("/riscv/rpmi/clock/down-rate-margin",
                       test_rpmi_clock_down_rate_margin);
        qtest_add_func("/riscv/rpmi/clock/rates",
                       test_rpmi_clock_rates);
        qtest_add_func("/riscv/rpmi/mm/attrs",
                       test_rpmi_mm_attrs);
        qtest_add_func("/riscv/rpmi/mm/variable-roundtrip",
                       test_rpmi_mm_variable_roundtrip);
        qtest_add_func("/riscv/rpmi/mm/process-restart-persistence",
                       test_rpmi_mm_process_restart_persistence);
        qtest_add_func("/riscv/rpmi/mm/rejects-bad-range",
                       test_rpmi_mm_rejects_bad_range);
        qtest_add_func("/riscv/rpmi/mm/rejects-bad-flash",
                       test_rpmi_mm_rejects_bad_flash);
        qtest_add_func("/riscv/rpmi/logging/log-data",
                       test_rpmi_logging_log_data);
    }

    if (qtest_has_machine("riscv-server-ref")) {
        qtest_add_func("/riscv/rpmi/rvserver-ref/machine/realize-off",
                       test_rpmi_rvserver_ref_machine_realize_off);
        qtest_add_func("/riscv/rpmi/rvserver-ref/machine/realize-default",
                       test_rpmi_rvserver_ref_machine_realize_default);
        qtest_add_func("/riscv/rpmi/rvserver-ref/fdt/service-nodes",
                       test_rpmi_rvserver_ref_fdt_service_nodes);
        qtest_add_func("/riscv/rpmi/rvserver-ref/fdt/legacy-nodes",
                       test_rpmi_rvserver_ref_fdt_legacy_nodes);
        qtest_add_func("/riscv/rpmi/rvserver-ref/fdt/default-nodes",
                       test_rpmi_rvserver_ref_fdt_default_nodes);
        qtest_add_func("/riscv/rpmi/rvserver-ref/rpmi/platform-info",
                       test_rpmi_rvserver_ref_platform_info);
        qtest_add_func("/riscv/rpmi/rvserver-ref/base/probe-service-groups",
                       test_rpmi_rvserver_ref_probe_service_groups);
        qtest_add_func("/riscv/rpmi/rvserver-ref/services/extended-ops",
                       test_rpmi_rvserver_ref_extended_service_ops);
        qtest_add_func("/riscv/rpmi/rvserver-ref/mm/variable-roundtrip",
                       test_rpmi_rvserver_ref_mm_variable_roundtrip);
        qtest_add_func("/riscv/rpmi/rvserver-ref/mm/"
                       "process-restart-persistence",
                       test_rpmi_rvserver_ref_mm_process_restart_persistence);
        qtest_add_func("/riscv/rpmi/rvserver-ref/hsm/hart-list",
                       test_rpmi_rvserver_ref_hsm_hart_list);
        qtest_add_func("/riscv/rpmi/rvserver-ref/migration/blocked",
                       test_rpmi_rvserver_ref_migration_blocked);
        qtest_add_func("/riscv/rpmi/rvserver-ref/migration/command-accepted",
                       test_rpmi_rvserver_ref_migration_command_accepted);
    }

    return g_test_run();
}
