/*
 * SPDX-License-Identifier: BSD-2-Clause
 *
 * Copyright (c) 2024 Ventana Micro Systems
 */

#include <vmsbmc.h>
#include "vmsbmc_internal.h"
#include "vmsbmc_internal_commands.h"
#include "vmsbmc_internal_context.h"

static enum vmsbmc_error handle_b2p_build_id(struct vmsbmc_context *cntx,
			struct vmsbmc_command *cmd,
			const struct vmsbmc_message *req_msg,
			struct vmsbmc_command_return *ret)
{
	struct vmsbmc_context_info *info = cntx->info;

	ret->out_data_len = 4;
	ret->out_data[0] = info->build_id[0];
	ret->out_data[1] = info->build_id[1];
	ret->out_data[2] = info->build_id[2];
	ret->out_data[3] = info->build_id[3];
	return VMSBMC_SUCCESS;
}

struct vmsbmc_command cmd_build_id = {
	.id = CMD_BLD_ID, .handle_b2p = &handle_b2p_build_id
};
