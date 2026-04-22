 /*
 * SPDX-License-Identifier: BSD-2-Clause
 *
 * Copyright (c) 2024 Ventana Micro Systems
 */

#include "vmsbmc_internal.h"
#include "vmsbmc_internal_commands.h"

extern struct vmsbmc_command cmd_cpu_info;
extern struct vmsbmc_command cmd_dimm_info;
extern struct vmsbmc_command cmd_spec_ver;
extern struct vmsbmc_command cmd_fw_ver;
extern struct vmsbmc_command cmd_build_id;
extern struct vmsbmc_command cmd_mfc_id;
extern struct vmsbmc_command cmd_dev_id;
extern struct vmsbmc_command cmd_sysreset_graceful;
extern struct vmsbmc_command cmd_sysreset;
extern struct vmsbmc_command cmd_sysshutdown_graceful;
extern struct vmsbmc_command cmd_sysshutdown;
extern struct vmsbmc_command cmd_fw_data;
extern struct vmsbmc_command cmd_logging;

/* Add commands in this table */
static struct vmsbmc_command *commands_table[] = {
    &cmd_logging,
	&cmd_cpu_info,
	&cmd_dimm_info,
	&cmd_spec_ver,
	&cmd_fw_ver,
	&cmd_fw_data,
	&cmd_build_id,
	&cmd_mfc_id,
	&cmd_dev_id,
	&cmd_sysreset_graceful,
	&cmd_sysreset,
	&cmd_sysshutdown_graceful,
	&cmd_sysshutdown,
};

struct vmsbmc_command *vmsbmc_find_command(vmsbmc_uint16_t cmd_id)
{
	vmsbmc_uint32_t i;

	for (i = 0; i < array_size(commands_table); i++) {
		if (!commands_table[i])
			break;
		if (commands_table[i]->id == cmd_id)
			return commands_table[i];
	}

	return NULL;
}
