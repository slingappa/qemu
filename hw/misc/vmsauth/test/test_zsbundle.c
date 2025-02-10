// SPDX-License-Identifier: BSD-2-Clause
/*
 *  Example zstage signed bundle verification program
 */

#include <stdio.h>
#include <unistd.h>
#include <fcntl.h>
#include <stdlib.h>

#include "vmsauth.h"
#include "authinfo.h"

//#define TEST_DEBUG

#define FOUR_KB  (4 * 1024)
vmsauth_uint8_t *zsb_p;

#if defined(TEST_DEBUG)
void memdump(const void *src, size_t count)
{
#define BFR_DATA_LIMIT  16

	const char *temp = src;
	unsigned char bfr_data[BFR_DATA_LIMIT];
	size_t bfr_counter, bfr_counter_limit;
	size_t remaining = count;

	printf("\nData Size : %06lu", count);

	while (remaining) {
		bfr_counter = 0;

		(remaining >= BFR_DATA_LIMIT) ?
		    (bfr_counter_limit = BFR_DATA_LIMIT) :
		    (bfr_counter_limit = remaining);

		while (bfr_counter < bfr_counter_limit) {
			bfr_data[bfr_counter] = *(temp + bfr_counter);
			bfr_counter++;
		}

		/* For simplicity, fill rest with ZERO's if required */
		while (bfr_counter < BFR_DATA_LIMIT) {
			bfr_data[bfr_counter] = 0x00;
			bfr_counter++;
		}

		printf("\n0x%p: %06lu "
		       "%02x%02x %02x%02x %02x%02x %02x%02x "
		       "%02x%02x %02x%02x %02x%02x %02x%02x",
		       temp, count - remaining,
		       bfr_data[1], bfr_data[0], bfr_data[3], bfr_data[2],
		       bfr_data[5], bfr_data[4], bfr_data[7], bfr_data[6],
		       bfr_data[9], bfr_data[8], bfr_data[11], bfr_data[10],
		       bfr_data[13], bfr_data[12], bfr_data[15], bfr_data[14]);

		temp = temp + bfr_counter_limit;
		remaining = remaining - bfr_counter_limit;
	}

	printf("\n0x%p: %06lu", temp, count - remaining);
}
#endif /* TEST_DEBUG */

static void print_bundle_info(size_t bundle_size)
{
	struct zstage_img_footer_s *ftr_p;
	struct zstage_img_header_s *hdr_p;

	hdr_p = (struct zstage_img_header_s *)(zsb_p);
	ftr_p = (struct zstage_img_footer_s *)(zsb_p + hdr_p->image_size);

	printf("\n Zstage Bin Size = %d", ftr_p->img_size);
	printf("\t Zstage Footer Size = %d", ftr_p->footer_size);
	printf("\t Zstage Bundle Size = %ld", bundle_size);
	printf("\n Number of Keys  = %d \t", ftr_p->keys_num);
	printf("\t Verification KeyId = %d", ftr_p->vkey_index);

#if defined(TEST_DEBUG)
	//memdump(hdr_p, bundle_size);
	memdump(ftr_p->pubk0_x,
		ftr_p->keys_num *
		(VMSAUTH_ECDSA384_PUBK_X_SIZE + VMSAUTH_ECDSA384_PUBK_Y_SIZE));
#endif /* TEST_DEBUG */
}

static enum vmsauth_error_t do_bundlev(const char *file)
{
	int fd;
	ssize_t filesize = 0, bytes_read = 0;

	fd = open(file, O_RDONLY);
	if (fd < 0) {
		printf("\n%s: input file: %s open failed\n", __func__, file);
		return 1;
	}

	filesize = lseek(fd, 0, SEEK_END);

	zsb_p = malloc(filesize);
	if (!zsb_p) {
		printf("\n%s: failed to allocate memory for size %ld\n",
		       __func__, filesize);
		close(fd);
		return 1;
	}

	lseek(fd, 0, SEEK_SET);

	while (bytes_read != filesize) {
		/* Reading 4 KB at a time */
		bytes_read += read(fd, zsb_p + bytes_read, FOUR_KB);

#if defined(TEST_DEBUG)
		printf("\n Read %ld bytes", bytes_read);
#endif /* TEST_DEBUG */
	}

	close(fd);

	print_bundle_info(filesize);

	return vmsauth_zstage_bundle(zsb_p);
}

int main(int argc, char *argv[])
{
	enum vmsauth_error_t err;
	char version[VMSAUTH_VERSION_STRLEN_MAX];

	printf("usage: ./test_zsbundle.elf path_to/zstage.bin.signed");

	if (argc != 2) {
		printf("\n. Please check usage and number of args.\n");
		return 0;
	}

	zsb_p = NULL;

	err = vmsauth_init(VMSAUTH_OPMODE_SW);

	printf("\nInitialising VMS Auth ... ");

	if (err != VMSAUTH_SUCCESS) {
		printf("Failed. Can't work with VMS Auth Library. !!!\n");
	} else {
		vmsauth_get_version(version, sizeof(version));

		printf("Succeeded.\nVMSAUTH Library Version returned by ");
		printf("vmsauth_get_version() ==>> (%s)", version);

		err = do_bundlev(argv[1]);

		printf("\nZstage Image Bundle Authentication ... ");
		printf("%s", err ? "Failed !!!\n" : "Succeeded.\n"
		       "All is well that ends well.\n");
	}

	return 0;
}
