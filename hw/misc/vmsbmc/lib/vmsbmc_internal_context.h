 /*
 * SPDX-License-Identifier: BSD-2-Clause
 *
 * Copyright (c) 2024 Ventana Micro Systems
 */

#ifndef __VMSBMC_INTERNAL_CONTEXT_H__
#define __VMSBMC_INTERNAL_CONTEXT_H__

#include <vmsbmc.h>

struct vmsbmc_context {
	/** Name of the context */
	const char *name;

	/** Underlying transport instance of the context */
	struct vmsbmc_transport *trans;

	/** Implementation specific operations */
	const struct vmsbmc_context_ops *ops;
	void *ops_priv;

	/** Implementation specific info */
	struct vmsbmc_context_info *info;

	/** Temporary request message */
	struct vmsbmc_message *req_msg;

	/** Temporary acknowledgment message */
	struct vmsbmc_message *ack_msg;
};

#endif
