/* SPDX-License-Identifier: BSD-2-Clause */
/*
 * Copyright (c) 2025 Ventana Micro Systems Inc.
 */

#ifndef __VMSAUTH_H__
#define __VMSAUTH_H__

#include "vmsauth_types.h"

/**
 * \defgroup A VMSAUTH library macros, enumerations and interface functions
 * @brief Macros, enums and functions defined, used and exposed by the VMSAUTH
 *        library.
 * @{
 */

/** VMSAUTH library version string maximum length in characters */
#define VMSAUTH_VERSION_STRLEN_MAX    24

/** SHA size macros */
#define VMSAUTH_SHA384_SIZE           48	/* size in bytes */
#define VMSAUTH_SHA512_SIZE           64	/* size in bytes */

/** ECDSA Public Key X and Y component size macros */
#define VMSAUTH_ECDSA384_PUBK_X_SIZE  48	/* size in bytes */
#define VMSAUTH_ECDSA384_PUBK_Y_SIZE  48	/* size in bytes */

/** ECDSA Signature R and S component size macros */
#define VMSAUTH_ECDSA384_SIGN_R_SIZE  48	/* size in bytes */
#define VMSAUTH_ECDSA384_SIGN_S_SIZE  48	/* size in bytes */

/** VMSAUTH Error Types */
enum vmsauth_error_t {
	/** Success */
	VMSAUTH_SUCCESS = 0,
	/** Not initialized */
	VMSAUTH_ERR_NOT_INITIALIZLED = -1,
	/** General failure */
	VMSAUTH_ERR_FAILED = -2,
	/** Service/ Feature not supported */
	VMSAUTH_ERR_NOT_SUPPORTED = -3,
	/** Invalid Parameter - Either NULL or Out of range value */
	VMSAUTH_ERR_INVALID_PARAM = -4
};

/** VMSAUTH Operating Mode wrt Cryptographic operations */
enum vmsauth_opmode_t {
	/** Cryptographic operations are done in software */
	VMSAUTH_OPMODE_SW,
	/** Cryptographic operations are done in hardware if supported */
	VMSAUTH_OPMODE_HW,
};

/** VMSAUTH SHA mode supported */
enum vmsauth_shamode_t {
	/** SHA value is 384-bit */
	VMSAUTH_SHA384,
	/** SHA value is 512-bit */
	VMSAUTH_SHA512,
};

/**
 * @brief Initialize the VMSAUTH library with the intended operating mode
 *
 * @param[in] opmode_type  operating mode type - hardware or software
 *
 * @return enum vmsauth_error_t values as per the below table
   <table>
   <tr><th> Value <th> Description </th></tr>
   <tr><td> VMSAUTH_ERR_INVALID_PARAM
       <td> The parameter value is not valid </tr>
   <tr><td> VMSAUTH_ERR_NOT_SUPPORTED
       <td> The given operating mode is unsupported </td>
   <tr><td> VMSAUTH_SUCCESS
       <td> VMSAUTH library initialized successfully </td>
   </table>
 */
enum vmsauth_error_t vmsauth_init(enum vmsauth_opmode_t opmode_type);

/**
 * @brief Obtain the version of VMSAUTH library (string form)
 *
 * @param[out] version  pointer where string value is to be copied
 * @param[in] size      capacity of the version string
 *
 * @return enum vmsauth_error_t values as per the below table
   <table>
   <tr><th> Value <th> Description </th></tr>
   <tr><td> VMSAUTH_ERR_INVALID_PARAM
       <td> The version param is NULL OR the size value is insufficient </tr>
   <tr><td> VMSAUTH_SUCCESS
       <td> VMSAUTH library string returned in version </td>
   </table>
 */
enum vmsauth_error_t vmsauth_get_version(char *version, vmsauth_size_t size);

/**
 * @brief Get the calculated SHA value for the input data provided
 *
 * The returned SHA value is in big-endian format.
 *
 * @param[in] shamode  The intended SHA mode / SHA size value desired
 * @param[in] data     Pointer to the input data for SHA calculation
 * @param[in] size     Size of the input data pointed to by @data
 * @param[out] hash    Pointer where calculated SHA value is to be stored.
 *                     Its size must be as per the @shamode_t.
 *
 * @return enum vmsauth_error_t values as per the below table
   <table>
   <tr><th> Value <th> Description </th></tr>
   <tr><td> VMSAUTH_ERR_NOT_INITIALIZLED
       <td> VMSAuth library not yet initialized </tr>
   <tr><td> VMSAUTH_ERR_INVALID_PARAM
       <td> The data/ hash param is NULL OR the shamode is out of range </td>
   <tr><td> VMSAUTH_ERR_FAILED
       <td> Failed to calculate SHA value </td>
   <tr><td> VMSAUTH_SUCCESS
       <td> Calculated SHA value returned in hash </td>
   </table>
 */
enum vmsauth_error_t vmsauth_calc_sha(enum vmsauth_shamode_t shamode,
				      vmsauth_uint8_t *data,
				      vmsauth_uint16_t size,
				      vmsauth_uint8_t *hash);

/**
 * @brief ECDSA Signature verification function
 *
 * All data at the pointer locations MUST be in big-endian format.
 * Only signature over SHA size VMSAUTH_SHA384 is supported/ can be verified
 * using the provided ECDSA Public Key.
 *
 * @param[in] shamode  Size of the SHA value which has been signed
 * @param[in] hash     Pointer to the SHA value which has been signed
 * @param[in] pubk_x   Pointer to the ECDSA Public Key X component
 * @param[in] pubk_y   Pointer to the ECDSA Public Key Y component
 * @param[in] sign_r   Pointer to the ECDSA Signature R component
 * @param[in] sign_s   Pointer to the ECDSA Signature S component
 *
 * @return enum vmsauth_error_t values as per the below table
   <table>
   <tr><th> Value <th> Description </th></tr>
   <tr><td> VMSAUTH_ERR_NOT_INITIALIZLED
       <td> VMSAuth library not yet initialized </tr>
   <tr><td> VMSAUTH_ERR_INVALID_PARAM
       <td> Some pointer param is NULL OR shamode is not VMSAUTH_SHA384 </td>
   <tr><td> VMSAUTH_ERR_FAILED
       <td> Failed to do ECDSA signature verification </td>
   <tr><td> VMSAUTH_SUCCESS
       <td> ECDSA signature verified successfully </td>
   </table>
 */
enum vmsauth_error_t vmsauth_ecdsa_sigv(enum vmsauth_shamode_t shamode,
					vmsauth_uint8_t *hash,
					vmsauth_uint8_t *pubk_x,
					vmsauth_uint8_t *pubk_y,
					vmsauth_uint8_t *sign_r,
					vmsauth_uint8_t *sign_s);

/**
 * @brief A dedicated function to facilitate zStage signed bundle end-to-end
 * data/ semantic authentication and signature verification.
 *
 * @param[in] bundle  Pointer to zStage signed bundle
 *
 * @return enum vmsauth_error_t values as per the below table
   <table>
   <tr><th> Value <th> Description </th></tr>
   <tr><td> VMSAUTH_ERR_NOT_INITIALIZLED
       <td> VMSAuth library not yet initialized </tr>
   <tr><td> VMSAUTH_ERR_NOT_SUPPORTED
       <td> Image is not of zStage </td>
   <tr><td> VMSAUTH_ERR_INVALID_PARAM
       <td> Issue with zStage signed bundle data semantics </td>
   <tr><td> VMSAUTH_ERR_FAILED
       <td> Failed to do zStage signed bundle authentication </td>
   <tr><td> VMSAUTH_SUCCESS
       <td> zStage signed bundle authenticated successfully </td>
   </table>
 */
enum vmsauth_error_t vmsauth_zstage_bundle(vmsauth_uint8_t *bundle);

/** @} */

#endif /* __VMSAUTH_H__ */
