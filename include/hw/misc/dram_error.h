/*
 * Generic DRAM Error Classification for RERI-Style Fault Emulation
 *
 * Copyright (c) Qualcomm Technologies, Inc. and/or its subsidiaries.
 *
 * Author: Hrishikesh Karanjikar <hkaranji@qti.qualcomm.com>
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 2 or
 * (at your option) any later version.
 */

#ifndef QEMU_DRAM_ERROR_H
#define QEMU_DRAM_ERROR_H

#include "qemu/typedefs.h"
#include "qemu/queue.h"
 
/*
 * DRAM error classification.
 *
 * These values describe *what kind* of fault is being modeled.
 * Policy (how/when the fault is injected) is intentionally separate.
 */
typedef enum DRAMErrorType {
    /*
     * No fault.
     */
    DRAM_ERROR_NONE = 0,

    /*
     * Single-bit error in a single DRAM cell.
     * May be transient or persistent.
     */
    DRAM_ERROR_SINGLE_BIT,

    /*
     * Multiple bits corrupted within a single word or cache line.
     * Often exceeds single-error-correction ECC capability.
     */
    DRAM_ERROR_MULTI_BIT,

    /*
     * Burst error affecting a contiguous range of bits or bytes.
     */
    DRAM_ERROR_BURST,

    /*
     * Persistent single-cell fault (stuck-at-0 / stuck-at-1).
     * Reappears on every access.
     */
    DRAM_ERROR_HARD_CELL,

    /*
     * Fault affecting an entire DRAM row.
     * Errors recur at multiple addresses sharing the same row.
     */
    DRAM_ERROR_ROW,

    /*
     * Clustered row fault, typically spanning neighboring rows
     * within a small architectural region (e.g., 2x2 MAT).
     */
    DRAM_ERROR_ROW_CLUSTER,

    /*
     * Fault localized to a DRAM column.
     * All cells sharing the same column may be affected.
     */
    DRAM_ERROR_COLUMN,

    /*
     * DRAM bank-local fault.
     * All errors are confined to a single bank.
     */
    DRAM_ERROR_BANK,

    /*
     * Retention-related fault.
     * Cells lose data over time if not refreshed or accessed.
     */
    DRAM_ERROR_RETENTION,

    /*
     * Access-induced fault caused by repeated activations
     * (e.g., RowHammer-like behavior).
     */
    DRAM_ERROR_ACCESS_DISTURB,

    /*
     * Address decoder or addressing fault.
     * Access may map to an unintended physical location.
     */
    DRAM_ERROR_ADDRESS_DECODER,

    /*
     * Chip-level fault affecting a single DRAM chip.
     * Often impacts many rows and banks.
     */
    DRAM_ERROR_CHIP,

    /*
     * Rank-level or DIMM-wide fault.
     * Usually fatal and escalates rapidly to uncorrectable errors.
     */
    DRAM_ERROR_RANK,

    /*
     * Reserved for future extensions.
     */
    DRAM_ERROR_MAX
} DRAMErrorType;

/*
 * DRAM error persistence model.
 *
 * Describes how the error behaves over time.
 */
typedef enum DRAMErrorPersistence {
    /*
     * Error occurs once and never repeats.
     */
    DRAM_ERROR_TRANSIENT = 0,

    /*
     * Error may recur intermittently.
     */
    DRAM_ERROR_INTERMITTENT,

    /*
     * Error is persistent and reoccurs on every access.
     */
    DRAM_ERROR_PERSISTENT,
} DRAMErrorPersistence;

/*
 * DRAM error visibility relative to ECC.
 *
 * Describes how the error would be observed by the system.
 */
typedef enum DRAMErrorSeverity {
    /*
     * Error is correctable by ECC (CE).
     */
    DRAM_ERROR_CORRECTABLE = 0,

    /*
     * Error is detectable but not correctable (UE).
     */
    DRAM_ERROR_UNCORRECTABLE,

    /*
     * Error is silent (data corruption without detection).
     */
    DRAM_ERROR_SILENT,
} DRAMErrorSeverity;

/*
 * DRAM error instance.
 *
 * This structure describes a single DRAM fault, including its
 * architectural scope, persistence, severity, and physical address
 * coverage. It does not encode injection policy or timing.
 */
typedef struct DRAMError {
    /*
     * Error classification.
     */
    DRAMErrorType type;

    /*
     * Temporal behavior of the error.
     */
    DRAMErrorPersistence persistence;

    /*
     * Visibility with respect to ECC / RAS.
     */
    DRAMErrorSeverity severity;

    /*
     * Physical address range affected by this error.
     *
     * The range is inclusive of base_addr and covers 'length' bytes.
     * For single-cell or single-bit errors, length may be 1 byte.
     */
    uint64_t base_addr;
    uint64_t length;

    /*
     * Bit mask describing which bits may be corrupted.
     *
     * A value of 0 means "all bits may be affected".
     * For single-bit faults, exactly one bit should be set.
     */
    uint64_t bit_mask;

    /*
     * Architectural locality identifiers.
     *
     * These fields scope the error to specific architectural domains.
     * A value of -1 means "not specified".
     */

    /* RISC-V hart ID that observes or triggers this error */
    int32_t hart_id;

    /* NUMA node associated with the faulty memory */
    int16_t numa_node_id;

    /* CPU socket owning the memory controller */
    int16_t socket_id;

    /* DRAM bank identifier */
    int16_t bank_id;

    /* DRAM row identifier */
    int16_t row_id;

    /* DRAM column identifier */
    int16_t column_id;

    /* DRAM chip / die identifier */
    int16_t chip_id;

    /*
     * Access-triggering state.
     *
     * Used for access-disturb or RowHammer-style faults.
     */
    uint64_t access_count;
    uint64_t access_threshold;

    /*
     * Time-based triggering state (in nanoseconds).
     *
     * Used for retention or decay-type faults.
     */
    uint64_t creation_time_ns;
    uint64_t activation_delay_ns;

    /*
     * Internal control flags.
     *
     * enabled:  Fault is active and may be injected
     * injected: Fault has already fired (for one-shot faults)
     */
    bool enabled;
    bool injected;

    /*
     * Linkage for global or per-region error lists.
     */
    QTAILQ_ENTRY(DRAMError) node;
} DRAMError;

#endif /* QEMU_DRAM_ERROR_H */
