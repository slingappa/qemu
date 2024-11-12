/*
 * SPDX-License-Identifier: BSD-2-Clause
 *
 * Copyright (c) 2024 Ventana Micro Systems
 */

#include <vmsbmc.h>
#include "vmsbmc_internal.h"
#include "vmsbmc_internal_commands.h"
#include "vmsbmc_internal_context.h"

static enum vmsbmc_error handle_b2p_sysreset_graceful(struct vmsbmc_context *cntx,
						      struct vmsbmc_command *cmd,
						      const struct vmsbmc_message *req_msg,
						      struct vmsbmc_command_return *ret)
{
	const struct vmsbmc_context_ops *ops = cntx->ops;
	void *ops_priv = cntx->ops_priv;
	enum vmsbmc_error rc;

	rc = ops->system_request(ops_priv, VMSBMC_SYSTEM_GRACEFUL_REBOOT);
	if (rc)
		return rc;

	return VMSBMC_SUCCESS;
}

struct vmsbmc_command cmd_sysreset_graceful = {
	.id = CMD_RST_REQ, .handle_b2p = &handle_b2p_sysreset_graceful
};

static enum vmsbmc_error handle_b2p_sysreset(struct vmsbmc_context *cntx,
					     struct vmsbmc_command *cmd,
					     const struct vmsbmc_message *req_msg,
					     struct vmsbmc_command_return *ret)
{
	const struct vmsbmc_context_ops *ops = cntx->ops;
	void *ops_priv = cntx->ops_priv;
	enum vmsbmc_error rc;

	rc = ops->system_request(ops_priv, VMSBMC_SYSTEM_REBOOT);
	if (rc)
		return rc;

	ret->skip_ack = true;
	return VMSBMC_SUCCESS;
}

struct vmsbmc_command cmd_sysreset = {
	.id = CMD_RST, .handle_b2p = &handle_b2p_sysreset
};
