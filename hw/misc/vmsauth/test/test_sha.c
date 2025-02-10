// SPDX-License-Identifier: BSD-2-Clause
/*
 *  Example SHA Calculation program
 */

#include <stdio.h>
#include <unistd.h>
#include <fcntl.h>

#include "vmsauth.h"

/* All sizes in bytes */
#define SHA384_SIZE  48
#define SHA512_SIZE  64

unsigned char bfr[4096];

static void calc_sha(const char *file)
{
	int fd, bytes = 0;
	size_t filesize = 0, i;

	fd = open(file, O_RDONLY);
	if (fd < 0) {
		printf("\n%s: input file: %s open failed\n", __func__, file);
		return;
	}

	while (1) {
		bytes = read(fd, &bfr, sizeof(bfr));

		if (!bytes && filesize)
			break;

		filesize += bytes;

		if (filesize > sizeof(bfr)) {
			printf("\nWARNING: Filesize greater than buffer size.");
			printf("\n         Supported filesize <= 4096\n");
			return;
		}
	}

	printf("\nComputing sha384 and sha512 of file: %s with filesize: %ld",
	       file, filesize);

	{
		unsigned char hash[SHA384_SIZE];

		vmsauth_calc_sha(VMSAUTH_SHA384, bfr, filesize, hash);

		printf("\n    => sha384: ");

		for (i = 0; i < sizeof(hash); i++)
			printf("%02x", hash[i]);
	}

	{
		unsigned char hash[SHA512_SIZE];

		vmsauth_calc_sha(VMSAUTH_SHA512, bfr, filesize, hash);

		printf("\n    => sha512: ");

		for (i = 0; i < sizeof(hash); i++)
			printf("%02x", hash[i]);
	}

	printf("\n");
}

int main(int argc, char *argv[])
{
	enum vmsauth_error_t err;
	char version[VMSAUTH_VERSION_STRLEN_MAX];

	if (argc != 2) {
		printf("Missing filepath arg for which sha to be calculated\n");
		return 0;
	}

	err = vmsauth_init(VMSAUTH_OPMODE_SW);

	printf("Initialising VMS Auth ... ");

	if (err != VMSAUTH_SUCCESS) {
		printf("Failed. Can't work with VMS Auth Library. !!!\n");
	} else {
		vmsauth_get_version(version, sizeof(version));

		printf("Succeeded.\nVMSAUTH Library Version returned by ");
		printf("vmsauth_get_version() ==>> (%s)", version);

		calc_sha(argv[1]);

		printf("\nAll is well that ends well.\n");
	}

	return 0;
}
