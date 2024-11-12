/*
 * SPDX-License-Identifier: BSD-2-Clause
 *
 * Copyright (c) 2024 Ventana Micro Systems Inc.
 */

#include <vmsbmc.h>
#include "vmsbmc_internal_context.h"
#include "vmsbmc_internal_commands.h"

#undef DEBUG

#ifdef DEBUG
#define DPRINTF(msg...)		vmsbmc_env_printf(msg)
#else
#define DPRINTF(msg...)
#endif

void vmsbmc_context_process_b2p_request(struct vmsbmc_context *cntx)
{
	struct vmsbmc_message *rmsg, *amsg;
	struct vmsbmc_command_return ret;
	struct vmsbmc_transport *trans;
	struct vmsbmc_command *cmd;
	enum vmsbmc_error rc;

	if (!cntx) {
		DPRINTF("%s: invalid parameters\n", __func__);
		return;
	}

	trans = cntx->trans;
	rmsg = cntx->req_msg;
	amsg = cntx->ack_msg;
	while (!vmsbmc_transport_has_rx(trans, VMSBMC_CHANNEL_B2P)) {
		rc = vmsbmc_transport_rx_message(trans, VMSBMC_CHANNEL_B2P, rmsg);
		if (rc) {
			DPRINTF("%s: failed to get Rx message (error %d)\n",
				__func__, rc);
			continue;
		}

		cmd = vmsbmc_find_command(rmsg->header.id);
		if (!cmd) {
			DPRINTF("%s: failed to find Rx command id\n",
				__func__);
			continue;
		}

		ret.skip_ack = false;
		ret.out_data = amsg->data;
		ret.out_data_len = 0;
		rc = cmd->handle_b2p(cntx, cmd, rmsg, &ret);
		if (rc) {
			DPRINTF("%s: failed to handle Rx message (error %d)\n",
				__func__, rc);
			continue;
		}

		if (ret.skip_ack)
			continue;

		amsg->header.id = rmsg->header.id;
		amsg->header.tag = rmsg->header.tag;
		amsg->header.resv = rmsg->header.resv;
		amsg->header.dlen = ret.out_data_len;
		rc = vmsbmc_transport_tx_message(trans, VMSBMC_CHANNEL_B2P, amsg);
		if (rc) {
			continue;
		}
	}
}

struct vmsbmc_context *vmsbmc_context_create(const char *name,
					     struct vmsbmc_transport *trans,
                                             struct vmsbmc_context_info *info,
					     const struct vmsbmc_context_ops *ops,
					     void *ops_priv)
{
	struct vmsbmc_context *cntx;

	if (!name || !trans || !info || !ops || !ops->system_request) {
		DPRINTF("%s: invalid parameters\n", __func__);
		return NULL;
	}

	cntx = vmsbmc_env_zalloc(sizeof(*cntx));
	if (!cntx) {
		DPRINTF("%s: %s: context allocation failed\n", __func__, name);
		return NULL;
	}

	cntx->name = name;
	cntx->trans = trans;
        cntx->info = info;
	cntx->ops = ops;
	cntx->ops_priv = ops_priv;

	cntx->req_msg = vmsbmc_env_zalloc(trans->max_message_size);
	if (!cntx->req_msg) {
		DPRINTF("%s: %s: request message allocation failed\n", __func__, name);
		goto fail_free_context;
	}

	cntx->ack_msg = vmsbmc_env_zalloc(trans->max_message_size);
	if (!cntx->ack_msg) {
		DPRINTF("%s: %s: acknowledgment message allocation failed\n", __func__, name);
		goto fail_free_req_msg;
	}

	return cntx;

fail_free_req_msg:
	vmsbmc_env_free(cntx->req_msg);
fail_free_context:
	vmsbmc_env_free(cntx);
	return NULL;
}

void vmsbmc_context_destroy(struct vmsbmc_context *cntx)
{
	if (!cntx)
		return;

	vmsbmc_env_free(cntx->req_msg);
	vmsbmc_env_free(cntx);
}
