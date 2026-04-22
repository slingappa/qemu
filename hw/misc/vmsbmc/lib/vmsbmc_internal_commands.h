 /*
 * SPDX-License-Identifier: BSD-2-Clause
 *
 * Copyright (c) 2024 Ventana Micro Systems
 */

#ifndef __VMSBMC_INTERNAL_COMMANDS_H__
#define __VMSBMC_INTERNAL_COMMANDS_H__

#include <vmsbmc.h>

enum vmsbmc_commands {
	CMD_SPEC_VER = 0,
	CMD_PROBE,
	CMD_LIST_CMDS,
	CMD_FW_VER,
	CMD_BLD_ID,
	CMD_MFC_ID,
	CMD_DEV_ID,
	CMD_SHN_REQ,
	CMD_SHN,
	CMD_RST_REQ,
	CMD_RST,
	CMD_CPU_FAULT_REASON,
	CMD_CPU_INFO,
	CMD_DIMM_INFO,
	CMD_FW_DATA,
    CMD_LOGGING,
	CMD_MAX
};

struct vmsbmc_command_return {
	vmsbmc_bool_t skip_ack;
	vmsbmc_uint8_t *out_data;
	vmsbmc_uint16_t out_data_len;
};

struct vmsbmc_command {
	vmsbmc_uint16_t id;
	enum vmsbmc_error (*handle_b2p)(struct vmsbmc_context *cntx,
					struct vmsbmc_command *cmd,
					const struct vmsbmc_message *req_msg,
					struct vmsbmc_command_return *ret);
	void *priv;
};

struct vmsbmc_command *vmsbmc_find_command(vmsbmc_uint16_t cmd_id);

#endif
