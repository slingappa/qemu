/* SPDX-License-Identifier: BSD-2-Clause */
/*
 * Copyright (c) 2025 Ventana Micro Systems Inc.
 */

#ifndef __AUTH_INFO_H__
#define __AUTH_INFO_H__

#include "vmsauth_types.h"

#define VMSAUTH_STR(x)         VMSAUTH_XSTR(x)
#define VMSAUTH_XSTR(x)        #x

#define VMSAUTH_VERSION_STR    "v" VMSAUTH_STR(VMSAUTH_VERSION_MAJOR) \
			       "." VMSAUTH_STR(VMSAUTH_VERSION_MINOR)

#define VMSAUTH_VERSION_MAJOR  1
#define VMSAUTH_VERSION_MINOR  2

#define ZSTAGE_FOOTER_MARKER  (0x00414E41544E4556ULL)	/* "VENTANA" */

#define ZSTAGE_FOOTER_VERSION  1

typedef
enum vmsauth_error_t calc_sha_fxn_ptr_t(vmsauth_uint8_t *data,
					vmsauth_uint32_t size,
					vmsauth_uint8_t *hash, int is_384);

typedef
enum vmsauth_error_t ecdsa_sign_verify_t(vmsauth_uint8_t *hash,
					 vmsauth_uint8_t *pubk_x,
					 vmsauth_uint8_t *pubk_y,
					 vmsauth_uint8_t *sign_r,
					 vmsauth_uint8_t *sign_s);

#define ZSTAGE_IMG_MAGIC  (0x6774737a)	/* "zstg" */

struct zstage_img_header_s {
	vmsauth_uint32_t jump_insn;
	vmsauth_uint32_t magic;
	vmsauth_uint32_t version;
	vmsauth_uint32_t reserved1;
	vmsauth_uint64_t image_run_addr;
	vmsauth_uint64_t image_size;

	/*
	 * There are other fields as well afterwards, but interest is only in
	 * image_size field. Hence rest all are not being added here.
	 */
};

struct zstage_img_footer_s {
	/* At Byte 0 offset here */
	vmsauth_uint64_t footer_marker;
	vmsauth_uint32_t footer_size;

	/* At Byte 12 offset here */
	vmsauth_uint8_t footer_version;

	vmsauth_uint8_t keys_num;	/* >= 1, <= 255 */
	/* Non-revoked Public Key index - to use for signature verification */
	vmsauth_uint8_t vkey_index;	/* 0 <= index < keys_num */

	vmsauth_uint8_t sign_shamode;

	/* At Byte 16 offset here */
	/* if img_shamode = SHA384, then img_hash[VMSAUTH_SHA384_SIZE]; */
	vmsauth_uint8_t img_hash[VMSAUTH_SHA512_SIZE];

	/* At Byte 80 offset here */
	vmsauth_uint8_t reserved[11];
	vmsauth_uint8_t img_shamode;

	/* At Byte 92 offset here */
	vmsauth_uint32_t img_size;

	/* At Byte 96 offset here */
	/* ECDSA384 Signature Output R and S values */
	vmsauth_uint8_t sign_r[VMSAUTH_ECDSA384_SIGN_R_SIZE];
	vmsauth_uint8_t sign_s[VMSAUTH_ECDSA384_SIGN_S_SIZE];

	/* At Byte 192 offset here */
	/*
	 * List of PuC Owner ECC keys_num - At Byte 96 offset. For signature
	 * verification, code picks public key at pubk0_x + (96 * pubkey_index).
	 */
	vmsauth_uint8_t pubk0_x[VMSAUTH_ECDSA384_PUBK_X_SIZE];
	vmsauth_uint8_t pubk0_y[VMSAUTH_ECDSA384_PUBK_Y_SIZE];

	/*
	 * Not further defining pubki_x & pubki_y members, but they will exist
	 * when keys_num >= 2. Hence, then 0 < i < keys_num.
	 */
};

/*
 * Auth Information structure
 */
struct vmsauth_info {
	vmsauth_bool_t is_initialized;
	calc_sha_fxn_ptr_t *calc_sha_fp;
	ecdsa_sign_verify_t *ecdsa_sigv_fp;
};

#if defined(AUTH_OWNER)
static struct vmsauth_info auth_info;
#endif /* AUTH_OWNER */

void auth_init_sw(struct vmsauth_info *auth_info_p);

enum vmsauth_error_t auth_sw_calc_sha(vmsauth_uint8_t *data,
				      vmsauth_uint32_t size,
				      vmsauth_uint8_t *hash, int is_384);

enum vmsauth_error_t auth_sw_ecdsa_sigv(vmsauth_uint8_t *hash,
					vmsauth_uint8_t *pubk_x,
					vmsauth_uint8_t *pubk_y,
					vmsauth_uint8_t *sign_r,
					vmsauth_uint8_t *sign_s);

#endif /* __AUTH_INFO_H__ */
