/*
 * RISC-V RPMI runtime librpmi loader.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "qemu/osdep.h"
#include <gmodule.h>

#define RISCV_RPMI_NO_RUNTIME_REMAP
#include "hw/misc/riscv_rpmi.h"

static GModule *riscv_rpmi_module;
static bool riscv_rpmi_runtime_checked;
static bool riscv_rpmi_runtime_loaded;
static RiscvRpmiApi riscv_rpmi_api_table;

const RiscvRpmiApi *riscv_rpmi_api;

bool riscv_rpmi_runtime_available(Error **errp)
{
    const char *missing_symbol = NULL;

    if (riscv_rpmi_runtime_checked) {
        if (!riscv_rpmi_runtime_loaded) {
            error_setg(errp, "librpmi.so.0 is unavailable");
        }
        return riscv_rpmi_runtime_loaded;
    }

    riscv_rpmi_runtime_checked = true;
    if (!g_module_supported()) {
        error_setg(errp, "runtime module loading is unavailable");
        return false;
    }

    riscv_rpmi_module = g_module_open("librpmi.so.0", G_MODULE_BIND_LOCAL);
    if (!riscv_rpmi_module) {
        error_setg(errp, "cannot load librpmi.so.0: %s", g_module_error());
        return false;
    }

#define RISCV_RPMI_RESOLVE_API(field, name) \
    if (!g_module_symbol(riscv_rpmi_module, #name, \
                         (gpointer *)&riscv_rpmi_api_table.field)) { \
        missing_symbol = #name; \
        goto fail; \
    }
    RISCV_RPMI_API_SYMBOLS(RISCV_RPMI_RESOLVE_API)
#undef RISCV_RPMI_RESOLVE_API

    riscv_rpmi_api = &riscv_rpmi_api_table;
    riscv_rpmi_runtime_loaded = true;
    return true;

fail:
    memset(&riscv_rpmi_api_table, 0, sizeof(riscv_rpmi_api_table));
    g_module_close(riscv_rpmi_module);
    riscv_rpmi_module = NULL;
    error_setg(errp, "librpmi.so.0 lacks required symbol %s", missing_symbol);
    return false;
}
