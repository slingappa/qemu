/*
 * SPDX-License-Identifier: BSD-2-Clause
 *
 * Copyright (c) 2024 Ventana Micro Systems
 */

#include <vmsbmc.h>
#include "vmsbmc_internal.h"
#include "vmsbmc_internal_commands.h"
#include "vmsbmc_internal_context.h"

static enum vmsbmc_error handle_b2p_fw_ver(struct vmsbmc_context *cntx,
			struct vmsbmc_command *cmd,
			const struct vmsbmc_message *req_msg,
			struct vmsbmc_command_return *ret)
{
	const struct vmsbmc_context_ops *ops = cntx->ops;
	void *ops_priv = cntx->ops_priv;
	struct vmsbmc_fwver_req *fw_msg = (struct vmsbmc_fwver_req *)req_msg->data;
        enum vmsbmc_error rc;

	rc = ops->fw_version(ops_priv, fw_msg);
	if (rc <= 0)
		return rc;

	ret->out_data_len = 4;
	*((vmsbmc_int32_t *) ret->out_data) = rc;

	return VMSBMC_SUCCESS;
}

struct vmsbmc_command cmd_fw_ver = {
	.id = CMD_FW_VER, .handle_b2p = &handle_b2p_fw_ver
};
