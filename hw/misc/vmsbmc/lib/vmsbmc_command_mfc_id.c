/*
 * SPDX-License-Identifier: BSD-2-Clause
 *
 * Copyright (c) 2024 Ventana Micro Systems
 */

#include <vmsbmc.h>
#include "vmsbmc_internal.h"
#include "vmsbmc_internal_commands.h"
#include "vmsbmc_internal_context.h"

static enum vmsbmc_error handle_b2p_mfc_id(struct vmsbmc_context *cntx,
			struct vmsbmc_command *cmd,
			const struct vmsbmc_message *req_msg,
			struct vmsbmc_command_return *ret)
{
	struct vmsbmc_context_info *info = cntx->info;

	ret->out_data_len = 2;
	ret->out_data[0] = info->mfc_id[0];
	ret->out_data[1] = info->mfc_id[1];

	return VMSBMC_SUCCESS;
}

struct vmsbmc_command cmd_mfc_id = {
	.id = CMD_MFC_ID, .handle_b2p = &handle_b2p_mfc_id
};
