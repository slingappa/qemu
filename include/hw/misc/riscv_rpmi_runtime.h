/*
 * SPDX-License-Identifier: GPL-2.0-or-later
 *
 * Runtime librpmi loader interface.
 */

#ifndef HW_MISC_RISCV_RPMI_RUNTIME_H
#define HW_MISC_RISCV_RPMI_RUNTIME_H

#include "qapi/error.h"
#include "librpmi.h"
#include "librpmi_mm_efi.h"

/* Keep this list in sync with the librpmi symbols used by QEMU's RPMI code. */
#define RISCV_RPMI_API_SYMBOLS(X) \
    X(context_add_group, rpmi_context_add_group) \
    X(context_create, rpmi_context_create) \
    X(context_destroy, rpmi_context_destroy) \
    X(context_process_a2p_request, rpmi_context_process_a2p_request) \
    X(context_process_group_events, rpmi_context_process_group_events) \
    X(context_remove_group, rpmi_context_remove_group) \
    X(hsm_create, rpmi_hsm_create) \
    X(hsm_destroy, rpmi_hsm_destroy) \
    X(hsm_process_state_changes, rpmi_hsm_process_state_changes) \
    X(mm_efi_register_service, rpmi_mm_efi_register_service) \
    X(clock_create, rpmi_service_group_clock_create) \
    X(clock_destroy, rpmi_service_group_clock_destroy) \
    X(cppc_create, rpmi_service_group_cppc_create) \
    X(cppc_destroy, rpmi_service_group_cppc_destroy) \
    X(hsm_group_create, rpmi_service_group_hsm_create) \
    X(hsm_group_destroy, rpmi_service_group_hsm_destroy) \
    X(logging_create, rpmi_service_group_logging_create) \
    X(logging_destroy, rpmi_service_group_logging_destroy) \
    X(mm_create, rpmi_service_group_mm_create) \
    X(mm_destroy, rpmi_service_group_mm_destroy) \
    X(sysmsi_create, rpmi_service_group_sysmsi_create) \
    X(sysmsi_destroy, rpmi_service_group_sysmsi_destroy) \
    X(sysmsi_inject, rpmi_service_group_sysmsi_inject) \
    X(syssusp_create, rpmi_service_group_syssusp_create) \
    X(syssusp_destroy, rpmi_service_group_syssusp_destroy) \
    X(shmem_create, rpmi_shmem_create) \
    X(shmem_destroy, rpmi_shmem_destroy) \
    X(shmem_write, rpmi_shmem_write) \
    X(transport_shmem_create, rpmi_transport_shmem_create) \
    X(transport_shmem_destroy, rpmi_transport_shmem_destroy)

typedef struct RiscvRpmiApi {
#define RISCV_RPMI_DECLARE_API(field, name) __typeof__(name) *field;
    RISCV_RPMI_API_SYMBOLS(RISCV_RPMI_DECLARE_API)
#undef RISCV_RPMI_DECLARE_API
} RiscvRpmiApi;

/* Set only after every function in RiscvRpmiApi has been resolved. */
extern const RiscvRpmiApi *riscv_rpmi_api;

#ifndef RISCV_RPMI_NO_RUNTIME_REMAP
#define rpmi_context_add_group (riscv_rpmi_api->context_add_group)
#define rpmi_context_create (riscv_rpmi_api->context_create)
#define rpmi_context_destroy (riscv_rpmi_api->context_destroy)
#define rpmi_context_process_a2p_request \
    (riscv_rpmi_api->context_process_a2p_request)
#define rpmi_context_process_group_events \
    (riscv_rpmi_api->context_process_group_events)
#define rpmi_context_remove_group (riscv_rpmi_api->context_remove_group)
#define rpmi_hsm_create (riscv_rpmi_api->hsm_create)
#define rpmi_hsm_destroy (riscv_rpmi_api->hsm_destroy)
#define rpmi_hsm_process_state_changes \
    (riscv_rpmi_api->hsm_process_state_changes)
#define rpmi_mm_efi_register_service (riscv_rpmi_api->mm_efi_register_service)
#define rpmi_service_group_clock_create (riscv_rpmi_api->clock_create)
#define rpmi_service_group_clock_destroy (riscv_rpmi_api->clock_destroy)
#define rpmi_service_group_cppc_create (riscv_rpmi_api->cppc_create)
#define rpmi_service_group_cppc_destroy (riscv_rpmi_api->cppc_destroy)
#define rpmi_service_group_hsm_create (riscv_rpmi_api->hsm_group_create)
#define rpmi_service_group_hsm_destroy (riscv_rpmi_api->hsm_group_destroy)
#define rpmi_service_group_logging_create (riscv_rpmi_api->logging_create)
#define rpmi_service_group_logging_destroy (riscv_rpmi_api->logging_destroy)
#define rpmi_service_group_mm_create (riscv_rpmi_api->mm_create)
#define rpmi_service_group_mm_destroy (riscv_rpmi_api->mm_destroy)
#define rpmi_service_group_sysmsi_create (riscv_rpmi_api->sysmsi_create)
#define rpmi_service_group_sysmsi_destroy (riscv_rpmi_api->sysmsi_destroy)
#define rpmi_service_group_sysmsi_inject (riscv_rpmi_api->sysmsi_inject)
#define rpmi_service_group_syssusp_create (riscv_rpmi_api->syssusp_create)
#define rpmi_service_group_syssusp_destroy (riscv_rpmi_api->syssusp_destroy)
#define rpmi_shmem_create (riscv_rpmi_api->shmem_create)
#define rpmi_shmem_destroy (riscv_rpmi_api->shmem_destroy)
#define rpmi_shmem_write (riscv_rpmi_api->shmem_write)
#define rpmi_transport_shmem_create (riscv_rpmi_api->transport_shmem_create)
#define rpmi_transport_shmem_destroy (riscv_rpmi_api->transport_shmem_destroy)
#endif

#endif
