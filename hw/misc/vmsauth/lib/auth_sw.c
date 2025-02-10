// SPDX-License-Identifier: BSD-2-Clause
/*
 * Copyright (c) 2025 Ventana Micro Systems Inc.
 */

#include "vmsauth.h"
#include "vmsauth_env.h"

#include "authdefs.h"
#include "authinfo.h"

#define MBEDTLS_ALLOW_PRIVATE_ACCESS
#include "mbedtls/sha512.h"
#include "mbedtls/ecdsa.h"
#include "mbedtls/asn1.h"

enum vmsauth_error_t auth_sw_calc_sha(vmsauth_uint8_t *data,
				      vmsauth_uint32_t size,
				      vmsauth_uint8_t *hash, int is_384)
{
	int ret = 1;
	static mbedtls_sha512_context ctx;
	static vmsauth_bool_t start_afresh = true;
	int remaining = size;
	int upload;
	enum vmsauth_error_t err = VMSAUTH_SUCCESS;

	if (start_afresh) {
		mbedtls_sha512_init(&ctx);

		ret = mbedtls_sha512_starts(&ctx, is_384);
		if (ret) {
			PR_ERRN("mbedtls_sha512_starts failed: errorcode = %d",
				ret);
			err = VMSAUTH_ERR_FAILED;
			goto exit;
		}
	}

	while (remaining) {
		if (remaining > 1024)
			upload = 1024;
		else
			upload = remaining;

		ret = mbedtls_sha512_update(&ctx, data, upload);
		if (ret) {
			PR_ERRN("mbedtls_sha512_update failed: errorcode = %d",
				ret);
			err = VMSAUTH_ERR_FAILED;
			goto exit;
		}

		remaining = remaining - upload;
		data = data + upload;
	}

	/* hash MUST be non-NULL in the call having final bunch of data */
	if (hash) {
		ret = mbedtls_sha512_finish(&ctx, hash);
		if (ret) {
			PR_ERRN("mbedtls_sha512_finish failed: errorcode = %d",
				ret);
			err = VMSAUTH_ERR_FAILED;
			goto exit;
		}

		/* next call - start like the very first call */
		start_afresh = true;
	} else {
		/* next call - resume from the point of last data fed */
		start_afresh = false;
	}

exit:
	/* in case of an error, start like the very first call */
	if (err)
		start_afresh = true;

	if (start_afresh)
		mbedtls_sha512_free(&ctx);

	return err;
}

static void setup_sigv_data(const char *title, vmsauth_uint8_t *dst_p,
			    vmsauth_uint8_t *src_p, vmsauth_size_t size)
{
#if defined(VMSAUTH_DEBUG)
	{
		vmsauth_size_t i;

		PR_INFO("%s", title);

		PR_NORM(" ");

		for (i = 0; i < size; i++)
			PR_NORM("%02x", src_p[i]);

		PR_NORM(" ");
	}
#endif /* VMSAUTH_DEBUG */

	if (dst_p)
		vmsauth_env_memcpy(dst_p, src_p, size);
}

/* Performs ECDSA384 Signature Verification ONLY */
enum vmsauth_error_t auth_sw_ecdsa_sigv(vmsauth_uint8_t *hash,
					vmsauth_uint8_t *pubk_x,
					vmsauth_uint8_t *pubk_y,
					vmsauth_uint8_t *sign_r,
					vmsauth_uint8_t *sign_s)
{

	int ret = 1;
	mbedtls_ecdsa_context ctx_sigv;
	vmsauth_uint8_t pubk[1 + VMSAUTH_ECDSA384_PUBK_X_SIZE +
			     VMSAUTH_ECDSA384_PUBK_Y_SIZE] = {
		0x04,
		/* Public Key X: VMSAUTH_ECDSA384_PUBK_X_SIZE bytes */
		/* Public Key Y: VMSAUTH_ECDSA384_PUBK_Y_SIZE bytes */
	};
	vmsauth_uint8_t sigv[5 + VMSAUTH_ECDSA384_SIGN_R_SIZE +
			     3 + VMSAUTH_ECDSA384_SIGN_S_SIZE] = {
		MBEDTLS_ASN1_SEQUENCE | MBEDTLS_ASN1_CONSTRUCTED,	// ASN.1 tag
		0x66,		/* Length of data to follow */
		MBEDTLS_ASN1_INTEGER,
		0x31,		/* Length of R part including padding */
		/*
		 * Padding - normally required if top bit of 1st byte of R is 1.
		 * Seemingly, no harm even if added irrespective of top bit val.
		 */
		0x00,
		/*
		 * R: VMSAUTH_ECDSA384_SIGN_R_SIZE bytes. Random values filled
		 *    for now. At runtime, actual values to use will be copied.
		 */
		0x4f, 0x5a, 0x4a, 0xf6, 0x7e, 0xbb, 0x1a, 0x24,
		0xbf, 0x8d, 0xf0, 0x0e, 0x1c, 0x5e, 0xf3, 0xe8,
		0x6c, 0x41, 0x40, 0x28, 0x4c, 0x84, 0x77, 0x29,
		0x00, 0xfc, 0xc3, 0x01, 0x57, 0xd5, 0x7f, 0x2d,
		0xb9, 0xa9, 0xc4, 0x39, 0x65, 0x37, 0xdb, 0x3a,
		0xd8, 0x19, 0x8b, 0x5c, 0x2e, 0x57, 0xea, 0x4a,
		MBEDTLS_ASN1_INTEGER,
		0x31,		/* Length of S part including padding */
		/*
		 * Padding - normally required if top bit of 1st byte of S is 1.
		 * Seemingly, no harm even if added irrespective of top bit val.
		 */
		0x00,
		/*
		 * S: VMSAUTH_ECDSA384_SIGN_S_SIZE bytes.
		 *    At runtime, actual values to use will be copied.
		 */
	};

	/* Support SECP384R1 curve ONLY for now */
	#define ECPARAMS  MBEDTLS_ECP_DP_SECP384R1

	mbedtls_ecdsa_init(&ctx_sigv);
	mbedtls_ecp_group_load(&ctx_sigv.grp, ECPARAMS);

	PR_INFO("Verifying signature wrt following data ...");

	setup_sigv_data("  => sha384: ", NULL, hash, VMSAUTH_SHA384_SIZE);
	setup_sigv_data("  => pubk.x: ", &pubk[1], pubk_x,
			VMSAUTH_ECDSA384_PUBK_X_SIZE);
	setup_sigv_data("  => pubk.y: ",
			&pubk[1 + VMSAUTH_ECDSA384_PUBK_X_SIZE], pubk_y,
			VMSAUTH_ECDSA384_PUBK_Y_SIZE);
	setup_sigv_data("  => sign.r: ", &sigv[5], sign_r,
			VMSAUTH_ECDSA384_SIGN_R_SIZE);
	setup_sigv_data("  => sign.s: ",
			&sigv[5 + VMSAUTH_ECDSA384_SIGN_R_SIZE + 3], sign_s,
			VMSAUTH_ECDSA384_SIGN_S_SIZE);

	ret = mbedtls_ecp_point_read_binary(&ctx_sigv.grp, &ctx_sigv.Q,
					    pubk, sizeof(pubk));
	if (ret) {
		PR_ERRN("mbedtls_ecp_point_read_binary failed: errorcode = %d",
			ret);
		goto exit;
	}

	/*
	 * All setup done. Now verify signature.
	 */
	ret = mbedtls_ecdsa_read_signature(&ctx_sigv, hash, VMSAUTH_SHA384_SIZE,
					   sigv, sizeof(sigv));
	if (ret) {
		PR_ERRN("mbedtls_ecdsa_read_signature failed: errorcode = %d",
			ret);
		goto exit;
	}

	PR_INFO("Signature Verification - Success !!!");

	mbedtls_ecdsa_free(&ctx_sigv);
	return VMSAUTH_SUCCESS;

exit:
	PR_ERRN("Signature Verification - Failure !!!");

	mbedtls_ecdsa_free(&ctx_sigv);
	return VMSAUTH_ERR_FAILED;
}

void auth_init_sw(struct vmsauth_info *auth_info_p)
{
	auth_info_p->calc_sha_fp = auth_sw_calc_sha;
	auth_info_p->ecdsa_sigv_fp = auth_sw_ecdsa_sigv;
	auth_info_p->is_initialized = true;
}
