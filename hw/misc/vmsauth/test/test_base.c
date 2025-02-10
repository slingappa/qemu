// SPDX-License-Identifier: BSD-2-Clause
/*
 *  Example base test program
 */

#include <stdio.h>

#include "vmsauth.h"

int main(int argc, char *argv[])
{
	enum vmsauth_error_t err;
	char version[VMSAUTH_VERSION_STRLEN_MAX];

	err = vmsauth_init(VMSAUTH_OPMODE_HW);

	if (err == VMSAUTH_ERR_NOT_SUPPORTED)
		err = vmsauth_init(VMSAUTH_OPMODE_SW);

	printf("Initialising VMS Auth ... ");

	if (err != VMSAUTH_SUCCESS) {
		printf("Failed. Can't work with VMS Auth Library. !!!\n");
	} else {
		vmsauth_get_version(version, sizeof(version));

		printf("Succeeded.\nVMSAUTH Library Version returned by ");
		printf("vmsauth_get_version() ==>> (%s)", version);
		printf("\nAll is well that ends well.\n");
	}

	return 0;
}
