// SPDX-License-Identifier: BSD-2-Clause
/*
 *  Example ECDSA384 Signature Verification program
 */

#include <stdio.h>
#include <unistd.h>
#include <fcntl.h>

#include "vmsauth.h"

//#define TEST_DEBUG

vmsauth_uint8_t sha[VMSAUTH_SHA384_SIZE];
vmsauth_uint8_t pubk_x[VMSAUTH_ECDSA384_PUBK_X_SIZE];
vmsauth_uint8_t pubk_y[VMSAUTH_ECDSA384_PUBK_Y_SIZE];
vmsauth_uint8_t sign_r[VMSAUTH_ECDSA384_SIGN_R_SIZE];
vmsauth_uint8_t sign_s[VMSAUTH_ECDSA384_SIGN_S_SIZE];

static void setup_data(const char *title, unsigned char *array_p,
		       const char *argv, size_t size)
{
	vmsauth_size_t i;

#if defined(TEST_DEBUG)
	printf("\n%s", title);
#endif

	for (i = 0; i < size; i = i + 2) {
#if defined(TEST_DEBUG)
		printf("%c%c", argv[i], argv[i + 1]);
#endif

		if ((argv[i] >= '0') && (argv[i] <= '9'))
			*(array_p + (i / 2)) = (argv[i] - '0') << 4;
		else if ((argv[i] >= 'a') && (argv[i] <= 'f'))
			*(array_p + (i / 2)) = 0xa0 + ((argv[i] - 'a') << 4);
		else if ((argv[i] >= 'A') && (argv[i] <= 'F'))
			*(array_p + (i / 2)) = 0xA0 + ((argv[i] - 'A') << 4);

		if ((argv[i + 1] >= '0') && (argv[i + 1] <= '9'))
			*(array_p + (i / 2)) |= (argv[i + 1] - '0');
		else if ((argv[i + 1] >= 'a') && (argv[i + 1] <= 'f'))
			*(array_p + (i / 2)) |= (0x0a + (argv[i + 1] - 'a'));
		else if ((argv[i + 1] >= 'A') && (argv[i + 1] <= 'F'))
			*(array_p + (i / 2)) |= (0x0A + (argv[i + 1] - 'A'));
	}
}

static enum vmsauth_error_t do_sigv(char *argv[])
{
	vmsauth_size_t data_size;

	data_size = (VMSAUTH_SHA384_SIZE * 2);
	setup_data("    => sha384: ", sha, argv[1], data_size);

	data_size = (VMSAUTH_ECDSA384_PUBK_X_SIZE * 2);
	setup_data("    => pubk.x: ", pubk_x, argv[2], data_size);

	data_size = (VMSAUTH_ECDSA384_PUBK_Y_SIZE * 2);
	setup_data("    => pubk.y: ", pubk_y, argv[3], data_size);

	data_size = (VMSAUTH_ECDSA384_SIGN_R_SIZE * 2);
	setup_data("    => sign.r: ", sign_r, argv[4], data_size);

	data_size = (VMSAUTH_ECDSA384_SIGN_S_SIZE * 2);
	setup_data("    => sign.s: ", sign_s, argv[5], data_size);

	return vmsauth_ecdsa_sigv(VMSAUTH_SHA384, sha, pubk_x, pubk_y, sign_r,
				  sign_s);
}

int main(int argc, char *argv[])
{
	enum vmsauth_error_t err;
	char version[VMSAUTH_VERSION_STRLEN_MAX];

	printf("usage: ./test_sigv.elf sha384 pubk.x pubk.y sign.r sign.s");
	printf(" (all data must be in big-endian format)");

	if (argc != 6) {
		printf("\n. Please check usage and number of args.\n");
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

		err = do_sigv(argv);

		printf("\nECDSA384 Signature Verification ... ");
		printf("%s", err ? "Failed !!!\n" : "Succeeded.\n"
		       "All is well that ends well.\n");
	}

	return 0;
}
