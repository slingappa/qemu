/*
 * SPDX-License-Identifier: BSD-2-Clause
 *
 * Copyright (c) 2024 Ventana Micro Systems
 */

#include <vmsbmc.h>
#include "vmsbmc_internal.h"
#include "vmsbmc_internal_commands.h"
#include "vmsbmc_internal_context.h"

enum vmsbmc_cpu_info_cmds {
	GET_NUM_CPUS = 0,
	GET_CPU_INFO
};

static enum vmsbmc_error handle_b2p_cpu_info(struct vmsbmc_context *cntx,
			struct vmsbmc_command *cmd,
			const struct vmsbmc_message *req_msg,
			struct vmsbmc_command_return *ret)
{
	struct vmsbmc_context_info *info = cntx->info;
	struct vmsbmc_transport *trans = cntx->trans;
	vmsbmc_uint32_t *data = (vmsbmc_uint32_t *)req_msg->data;
	struct vmsbmc_cpu_info *cpu_info;
	vmsbmc_uint32_t cpu_idx;

	switch (vmsbmc_to_xe32(trans->is_be, data[0])) {
	case GET_NUM_CPUS:
		ret->out_data_len = sizeof(info->num_cpus);
		*((vmsbmc_uint32_t *)ret->out_data) = vmsbmc_to_xe32(
							trans->is_be,
							info->num_cpus);
		break;

	case GET_CPU_INFO:
		cpu_idx = vmsbmc_to_xe32(trans->is_be, data[1]);
		if (cpu_idx < info->num_cpus) {
			ret->out_data_len = sizeof(struct vmsbmc_cpu_info);
			cpu_info = (struct vmsbmc_cpu_info *)ret->out_data;
			vmsbmc_env_memcpy(cpu_info, &info->cpu_info[cpu_idx],
					  sizeof(*cpu_info));
			cpu_info->id = vmsbmc_to_xe64(trans->is_be,
						cpu_info->id);
			cpu_info->max_speed_mhz = vmsbmc_to_xe64(trans->is_be,
						cpu_info->max_speed_mhz);
			cpu_info->min_speed_mhz = vmsbmc_to_xe32(trans->is_be,
						cpu_info->min_speed_mhz);
			cpu_info->cur_speed_mhz = vmsbmc_to_xe32(trans->is_be,
						cpu_info->cur_speed_mhz);
			cpu_info->core_count = vmsbmc_to_xe16(trans->is_be,
						cpu_info->core_count);
			cpu_info->max_threads = vmsbmc_to_xe16(trans->is_be,
						cpu_info->max_threads);
			cpu_info->attrs = vmsbmc_to_xe64(trans->is_be,
						cpu_info->attrs);

		} else {
			ret->out_data_len = 0;
		}
		break;

	default:
		ret->out_data_len = 0;
	}

	return VMSBMC_SUCCESS;
}

struct vmsbmc_command cmd_cpu_info = {
	.id = CMD_CPU_INFO, .handle_b2p = &handle_b2p_cpu_info
};
