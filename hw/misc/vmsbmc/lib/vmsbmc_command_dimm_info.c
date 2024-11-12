/*
 * SPDX-License-Identifier: BSD-2-Clause
 *
 * Copyright (c) 2024 Ventana Micro Systems
 */

#include <vmsbmc.h>
#include "vmsbmc_internal.h"
#include "vmsbmc_internal_commands.h"
#include "vmsbmc_internal_context.h"

enum vmsbmc_dimm_info_cmds {
	GET_NUM_DIMMS = 0,
	GET_DIMM_INFO
};

static enum vmsbmc_error handle_b2p_dimm_info(struct vmsbmc_context *cntx,
			struct vmsbmc_command *cmd,
			const struct vmsbmc_message *req_msg,
			struct vmsbmc_command_return *ret)
{
	struct vmsbmc_context_info *info = cntx->info;
	struct vmsbmc_transport *trans = cntx->trans;
	vmsbmc_uint32_t *data = (vmsbmc_uint32_t *)req_msg->data;
	struct vmsbmc_dimm_info *dimm_info;
	vmsbmc_uint32_t dimm_idx;

	switch (vmsbmc_to_xe32(trans->is_be, data[0])) {
	case GET_NUM_DIMMS:
		ret->out_data_len = sizeof(info->num_dimms);
		*((vmsbmc_uint32_t *)ret->out_data) = vmsbmc_to_xe32(
							trans->is_be,
							info->num_dimms);
		break;

	case GET_DIMM_INFO:
		dimm_idx = vmsbmc_to_xe32(trans->is_be, data[1]);
		if (dimm_idx < info->num_dimms) {
			ret->out_data_len = sizeof(struct vmsbmc_dimm_info);
			dimm_info = (struct vmsbmc_dimm_info *)ret->out_data;
			vmsbmc_env_memcpy(dimm_info, &info->dimm_info[dimm_idx],
					  sizeof(*dimm_info));
			dimm_info->data_width = vmsbmc_to_xe16(trans->is_be,
						dimm_info->data_width);
			dimm_info->size_kb = vmsbmc_to_xe64(trans->is_be,
						dimm_info->size_kb);
			dimm_info->max_speed_mhz = vmsbmc_to_xe32(trans->is_be,
						dimm_info->max_speed_mhz);
			dimm_info->cur_speed_mhz = vmsbmc_to_xe32(trans->is_be,
						dimm_info->cur_speed_mhz);

		} else {
			ret->out_data_len = 0;
		}
		break;

	default:
		ret->out_data_len = 0;
	}

	return VMSBMC_SUCCESS;
}

struct vmsbmc_command cmd_dimm_info = {
	.id = CMD_DIMM_INFO, .handle_b2p = &handle_b2p_dimm_info
};
