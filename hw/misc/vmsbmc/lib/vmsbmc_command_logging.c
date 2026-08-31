/*
 * SPDX-License-Identifier: BSD-2-Clause
 *
 * Copyright (c) 2026 Qualcomm Inc.
 *
 * Author: Subrahmanya Lingappa <subrahmanya.lingappa@qualcomm.com>
 *
 */

#include <vmsbmc.h>
#include "vmsbmc_internal.h"
#include "vmsbmc_internal_commands.h"
#include "vmsbmc_internal_context.h"

static enum vmsbmc_error handle_b2p_logging(struct vmsbmc_context *cntx,
                        struct vmsbmc_command *cmd,
                        const struct vmsbmc_message *req_msg,
                        struct vmsbmc_command_return *ret)
{
    struct vmsbmc_context_info *info = cntx->info;
    const struct vmsbmc_context_ops *ops = cntx->ops;
    void *ops_priv = cntx->ops_priv;
    struct vmsbmc_logging_info logging_info = { 0 };
    vmsbmc_uint32_t *data = (vmsbmc_uint32_t *)ret->out_data;

    if (!ops || !ops->get_logging_info ||
        ops->get_logging_info(ops_priv, &logging_info) != VMSBMC_SUCCESS) {
        logging_info = info->logging_info;
    }

    data[0] = vmsbmc_to_xe32(cntx->trans->is_be, logging_info.type);
    data[1] = vmsbmc_to_xe32(cntx->trans->is_be, logging_info.len);
    data[2] = vmsbmc_to_xe32(cntx->trans->is_be, logging_info.data[0]);
    data[3] = vmsbmc_to_xe32(cntx->trans->is_be, logging_info.data[1]);
    data[4] = vmsbmc_to_xe32(cntx->trans->is_be, logging_info.data[2]);
    ret->out_data_len = 20;

#ifdef DEBUG
    for (int i = 0; i < 5; i++) {

        vmsbmc_uint32_t dt = ((const vmsbmc_uint32_t *)data)[i];
        DPRINTF("LOGGING TX : data[%d] : %x\n", i, dt);
    }
#endif

    return VMSBMC_SUCCESS;
}

struct vmsbmc_command cmd_logging = {
    .id = CMD_LOGGING, .handle_b2p = &handle_b2p_logging
};
