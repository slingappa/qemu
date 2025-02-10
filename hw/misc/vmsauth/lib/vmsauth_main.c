// SPDX-License-Identifier: BSD-2-Clause
/*
 * Copyright (c) 2025 Ventana Micro Systems Inc.
 */

#include "vmsauth.h"
#include "vmsauth_env.h"

#include "authdefs.h"
#define AUTH_OWNER
#include "authinfo.h"

enum vmsauth_error_t vmsauth_init(enum vmsauth_opmode_t opmode_type)
{
	struct vmsauth_info init_info;

	switch (opmode_type) {
	case VMSAUTH_OPMODE_SW:
		auth_init_sw(&init_info);
		break;

	case VMSAUTH_OPMODE_HW:
		PR_ERRR("HW Mode Init Not Yet Supported");
		auth_info.is_initialized = false;
		return VMSAUTH_ERR_NOT_SUPPORTED;

	default:
		PR_ERRR("Invalid Parameter");
		return VMSAUTH_ERR_INVALID_PARAM;
	}

	vmsauth_env_memcpy(&auth_info, &init_info, sizeof(auth_info));

	/* Print banner */
	PR_INFO("===========================================================");
#ifdef VMSAUTH_VERSION_GIT
	PR_INFO("VMSAUTH Library Version (%s)", VMSAUTH_VERSION_GIT);
#else
	PR_INFO("VMSAUTH Library Version (%s)", VMSAUTH_VERSION_STR);
#endif
	PR_INFO("===========================================================");
	PR_NORM("\n");

	return VMSAUTH_SUCCESS;
}

enum vmsauth_error_t vmsauth_get_version(char *version, vmsauth_size_t size)
{
	char *version_str;
	vmsauth_size_t version_len;

	if (!version) {
		PR_ERRR("Invalid Parameter - version is NULL");
		return VMSAUTH_ERR_INVALID_PARAM;
	}

#ifdef VMSAUTH_VERSION_GIT
	version_str = (char *)VMSAUTH_VERSION_GIT;
#else
	version_str = (char *)VMSAUTH_VERSION_STR;
#endif

	version_len = vmsauth_env_strnlen(version_str,
					  VMSAUTH_VERSION_STRLEN_MAX - 1);

	if (size < version_len) {
		PR_ERRR("Invalid Parameter - check version size");
		return VMSAUTH_ERR_INVALID_PARAM;
	}

	vmsauth_env_strncpy(version, version_str, version_len + 1);

	return VMSAUTH_SUCCESS;
}

enum vmsauth_error_t vmsauth_calc_sha(enum vmsauth_shamode_t shamode,
				      vmsauth_uint8_t *data,
				      vmsauth_uint16_t size,
				      vmsauth_uint8_t *hash)
{
	int is_384;
	enum vmsauth_error_t err;

	if (!auth_info.is_initialized) {
		PR_ERRR("VMS Auth not initialized");
		return VMSAUTH_ERR_NOT_INITIALIZLED;
	}

	if (!data || !hash) {
		PR_ERRR("Invalid Parameter - data or hash is NULL");
		return VMSAUTH_ERR_INVALID_PARAM;
	}

	switch (shamode) {
	case VMSAUTH_SHA384:
		is_384 = 1;
		break;

	case VMSAUTH_SHA512:
		is_384 = 0;
		break;

	default:
		PR_ERRR("Invalid Parameter - shamode");
		return VMSAUTH_ERR_INVALID_PARAM;
	}

	err = auth_info.calc_sha_fp(data, size, hash, is_384);

	if (!err) {
		PR_INFO("SHA Calculation - Success !!!");
		PR_NORM("\n");
	} else {
		PR_ERRR("SHA Calculation - Failure !!!");
	}

	return err;
}

enum vmsauth_error_t vmsauth_ecdsa_sigv(enum vmsauth_shamode_t shamode,
					vmsauth_uint8_t *hash,
					vmsauth_uint8_t *pubk_x,
					vmsauth_uint8_t *pubk_y,
					vmsauth_uint8_t *sign_r,
					vmsauth_uint8_t *sign_s)
{
	enum vmsauth_error_t err;

	if (!auth_info.is_initialized) {
		PR_ERRR("VMS Auth not initialized");
		return VMSAUTH_ERR_NOT_INITIALIZLED;
	}

	if (!hash || !pubk_x || !pubk_y || !sign_r || !sign_s) {
		PR_ERRR("Invalid Parameter - some pointer is NULL");
		return VMSAUTH_ERR_INVALID_PARAM;
	}

	switch (shamode) {
	case VMSAUTH_SHA384:
		break;

	default:
		PR_ERRR("Invalid Parameter - Signature verification supported "
			"only on SHA384");
		return VMSAUTH_ERR_INVALID_PARAM;
	}

	err = auth_info.ecdsa_sigv_fp(hash, pubk_x, pubk_y, sign_r, sign_s);

	PR_NORM("\n");

	return err;
}

static enum vmsauth_error_t validate_header(struct zstage_img_header_s *hdr_p)
{
	/* Ensure image header belongs to zstage ONLY */
	if (hdr_p->magic == ZSTAGE_IMG_MAGIC)
		return VMSAUTH_SUCCESS;

	PR_ERRN("Header magic number mismatch Rx = 0x%x vs Ex = 0x%x",
		hdr_p->magic, ZSTAGE_IMG_MAGIC);

	return VMSAUTH_ERR_NOT_SUPPORTED;
}

static enum vmsauth_error_t validate_footer(struct zstage_img_header_s *hdr_p,
					    struct zstage_img_footer_s *ftr_p)
{
	vmsauth_uint8_t *pad_byte_p, i;

	/* Ensure footer marker is as desired */
	if (ftr_p->footer_marker != ZSTAGE_FOOTER_MARKER) {
		PR_ERRN("Footer Marker mismatch Rx = 0x%lx vs Ex = 0x%llx",
			ftr_p->footer_marker, ZSTAGE_FOOTER_MARKER);
		return VMSAUTH_ERR_INVALID_PARAM;
	}

	/* Ensure footer version is as desired */
	if (ftr_p->footer_version != ZSTAGE_FOOTER_VERSION) {
		PR_ERRN("Footer Version mismatch Rx = 0x%02x vs Ex = 0x%02x",
			ftr_p->footer_version, ZSTAGE_FOOTER_VERSION);
		return VMSAUTH_ERR_INVALID_PARAM;
	}

	/* Ensure keys lie within the image footer space */
	if ((ftr_p->pubk0_x + (ftr_p->keys_num *
			       (VMSAUTH_ECDSA384_PUBK_X_SIZE +
				VMSAUTH_ECDSA384_PUBK_Y_SIZE))) >
	    (vmsauth_uint8_t *)ftr_p + ftr_p->footer_size) {
		PR_ERRN("Number of Keys %d overshooting Image Footer space",
			ftr_p->keys_num);
		return VMSAUTH_ERR_INVALID_PARAM;
	}

	/* Ensure verification key index is within range */
	if (ftr_p->vkey_index >= ftr_p->keys_num) {
		PR_ERRN("Invalid verification key index %d (MUST NOT be >= %d)",
			ftr_p->vkey_index, ftr_p->keys_num);
		return VMSAUTH_ERR_INVALID_PARAM;
	}

	/* Ensure Signature SHAMode is SHA384 ONLY */
	if ((enum vmsauth_shamode_t)ftr_p->sign_shamode != VMSAUTH_SHA384) {
		PR_ERRN("Invalid Signature SHAMode %d (MUST be == %d)",
			ftr_p->sign_shamode, VMSAUTH_SHA384);
		return VMSAUTH_ERR_INVALID_PARAM;
	}

	/* Ensure padding bytes as desired are actually there in the footer */
	for (i = 0; i < sizeof(ftr_p->reserved); i++) {
		pad_byte_p = ftr_p->reserved + i;

		if (*pad_byte_p) {
			PR_ERRN("Padding Byte @ 0x%p = 0x%02x (MUST be 0x00)",
				pad_byte_p, *pad_byte_p);
			return VMSAUTH_ERR_INVALID_PARAM;
		}
	}

	/* Ensure Image SHAMode is SHA512 ONLY */
	if ((enum vmsauth_shamode_t)ftr_p->img_shamode != VMSAUTH_SHA512) {
		PR_ERRN("Invalid Image SHAMode %d (MUST be == %d)",
			ftr_p->img_shamode, VMSAUTH_SHA512);
		return VMSAUTH_ERR_INVALID_PARAM;
	}

	/* Ensure image size is same in header and footer */
	if (hdr_p->image_size != ftr_p->img_size) {
		PR_ERRN("Image Size mismatch in Header = %ld vs Footer = %d",
			hdr_p->image_size, ftr_p->img_size);
		return VMSAUTH_ERR_INVALID_PARAM;
	}

	/* Ensure source image hash matches that is set in footer */
	{
		int is_384;
		vmsauth_uint8_t img_hash[VMSAUTH_SHA512_SIZE];

		is_384 = (ftr_p->img_shamode == VMSAUTH_SHA512) ? 0 : 1;

		auth_info.calc_sha_fp((vmsauth_uint8_t *)hdr_p,
				      ftr_p->img_size, img_hash, is_384);

		if (vmsauth_env_memcmp(img_hash, ftr_p->img_hash,
				       VMSAUTH_SHA512_SIZE)) {
			PR_ERRN("Image Hash mismatch vs Footer");
			return VMSAUTH_ERR_INVALID_PARAM;
		}
	}

	return VMSAUTH_SUCCESS;
}

enum vmsauth_error_t vmsauth_zstage_bundle(vmsauth_uint8_t *bundle)
{
	struct zstage_img_header_s *hdr_p;
	struct zstage_img_footer_s *ftr_p;
	vmsauth_uint16_t offset;
	enum vmsauth_error_t err;
	int is_384;
	vmsauth_uint32_t size;
	vmsauth_uint8_t ftr_hash[VMSAUTH_SHA384_SIZE];

	if (!auth_info.is_initialized) {
		PR_ERRR("VMS Auth not initialized");
		return VMSAUTH_ERR_NOT_INITIALIZLED;
	}

	if (!bundle) {
		PR_ERRR("Invalid Parameter - bundle pointer is NULL");
		return VMSAUTH_ERR_INVALID_PARAM;
	}

	PR_INFO("Authenticating Image Bundle ...");

	hdr_p = (struct zstage_img_header_s *)(bundle);
	ftr_p = (struct zstage_img_footer_s *)(bundle + hdr_p->image_size);

	err = validate_header(hdr_p);
	if (err) {
		PR_ERRR("Not a supported image !!!");
		return err;
	}

	err = validate_footer(hdr_p, ftr_p);
	if (err) {
		PR_ERRR("Image Footer Validation - Failure !!!");
		return err;
	}

	/*
	 * Calculate hash from footer contents that is expected to have been
	 * signed. This is required to be sent as the first parameter to the
	 * ECDSA384 signature verification function subsequently.
	 */
	is_384 = (ftr_p->sign_shamode == VMSAUTH_SHA512) ? 0 : 1;
	size = ftr_p->sign_r - (vmsauth_uint8_t *)ftr_p;
	auth_info.calc_sha_fp((vmsauth_uint8_t *)ftr_p, size, NULL, is_384);
	/* Feed the data again as is done at source */
	auth_info.calc_sha_fp((vmsauth_uint8_t *)ftr_p, size, NULL, is_384);

	size = (vmsauth_uint8_t *)ftr_p + ftr_p->footer_size - ftr_p->pubk0_x;
	auth_info.calc_sha_fp(ftr_p->pubk0_x, size, ftr_hash, is_384);

	/* Safe to proceed for signature verification now */
	offset =
	    ftr_p->vkey_index *
	    (VMSAUTH_ECDSA384_PUBK_X_SIZE + VMSAUTH_ECDSA384_PUBK_Y_SIZE);

	err = auth_info.ecdsa_sigv_fp(ftr_hash, ftr_p->pubk0_x + offset,
				      ftr_p->pubk0_y + offset, ftr_p->sign_r,
				      ftr_p->sign_s);

	if (!err) {
		PR_INFO("Image Bundle Authentication - Success !!!");
		PR_NORM("\n");
	} else {
		PR_ERRR("Image Bundle Authentication - Failure !!!");
	}

	return err;
}
