/*
 * SPDX-License-Identifier: BSD-2-Clause
 *
 * Copyright (c) 2024 Ventana Micro Systems
 */

#include <vmsbmc.h>
#include "vmsbmc_internal.h"
#include "vmsbmc_internal_commands.h"
#include "vmsbmc_internal_context.h"

#define VMBMC_SPEC_VER_MINOR 1
#define VMBMC_SPEC_VER_MAJOR 2

static enum vmsbmc_error handle_b2p_spec_ver(struct vmsbmc_context *cntx,
			struct vmsbmc_command *cmd,
			const struct vmsbmc_message *req_msg,
			struct vmsbmc_command_return *ret)
{
	ret->out_data_len = 2;
	ret->out_data[0] = VMBMC_SPEC_VER_MINOR;
	ret->out_data[1] = VMBMC_SPEC_VER_MAJOR;

	return VMSBMC_SUCCESS;
}

struct vmsbmc_command cmd_spec_ver = {
	.id = CMD_SPEC_VER, .handle_b2p = &handle_b2p_spec_ver
};
