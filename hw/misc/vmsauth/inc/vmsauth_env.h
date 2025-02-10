/* SPDX-License-Identifier: BSD-2-Clause */
/*
 * Copyright (c) 2025 Ventana Micro Systems Inc.
 */

#ifndef __VMSAUTH_ENV_H__
#define __VMSAUTH_ENV_H__

#include "vmsauth_types.h"

/******************************************************************************/

/**
 * \defgroup STRING_ENV String Environment Functions
 * @brief String functions used by library which must be provided by the
 * platform firmware.
 * @{
 */

/**
 * @brief compare memory from one place to another
 *
 * @param[in] s1	pointer to src1
 * @param[in] s2	pointer to src2
 * @param[in] n		number of bytes to compare
 * @return void *	Pointer to destination
 */
static inline int vmsauth_env_memcmp(void *s1, void *s2, vmsauth_size_t n)
{
	char *temp1 = s1;
	char *temp2 = s2;

	while (n > 0) {
		if (*temp1 < *temp2)
			return -1;
		if (*temp1 > *temp2)
			return 1;
		temp1++;
		temp2++;
		n--;
	}

	return 0;
}

/**
 * @brief Copy memory from one place to another
 *
 * @param[in] dest	pointer to destination
 * @param[in] src	pointer to destination
 * @param[in] n		number of bytes to copy
 * @return void *	Pointer to destination
 */
static inline void *vmsauth_env_memcpy(void *dest, const void *src,
				       vmsauth_size_t n)
{
	char *temp1 = dest;
	const char *temp2 = src;

	while (n > 0) {
		*temp1++ = *temp2++;
		n--;
	}

	return dest;
}

/**
 * @brief Write or fill a memory range with a character
 *
 * @param[in] dest	pointer to destination
 * @param[in] c		character to write of fill
 * @param[in] n		number of bytes to write
 * @return void *	Pointer to destination
 */
static inline void *vmsauth_env_memset(void *dest, int c, vmsauth_size_t n)
{
	char *temp = dest;

	while (n > 0) {
		n--;
		*temp++ = c;
	}

	return dest;
}

/**
 * @brief Get length of a fixed size string
 *
 * @param[in] dest	pointer to string buffer
 * @param[in] count	number of max chars to count
 * @return vmsauth_size_t  number of chars in string limited by count
 */
static inline vmsauth_size_t vmsauth_env_strnlen(const char *str,
						 vmsauth_size_t count)
{
	vmsauth_size_t ret = 0;

	while (*str != '\0' && ret < count) {
		ret++;
		str++;
	}

	return ret;
}

/**
 * @brief Copy string limited by count
 *
 * @param[in] dest	pointer to string destination buffer
 * @param[in] src	pointer to string source buffer
 * @param[in] count	number of max chars to count
 * @return char *	pointer to string destination buffer
 */
static inline char *vmsauth_env_strncpy(char *dest, const char *src,
					vmsauth_size_t count)
{
	char *ret = dest;

	while (count && *src != '\0') {
		*dest++ = *src++;
		count -= 1;
	}

	vmsauth_env_memset(dest, '\0', count);
	return ret;
}

/** @} */

/******************************************************************************/

/**
 * \defgroup HEAP_ENV Heap Environment Functions
 * @brief Memory allocation functions used by library which must be provided by
 * the platform firmware.
 * @{
 */

/**
 * @brief Dynamically allocate zero initialized memory of specified size
 *
 * @param[in] size	Size(bytes) of the memory block to be allocated
 * @return void *	Pointer to the allocated memory block
 */
void *vmsauth_env_zalloc(vmsauth_size_t size);

/**
 * @brief Dynamically free the memory pointer to by ptr
 *
 * @param[in] ptr	Pointer to memory
 */
void vmsauth_env_free(void *ptr);

/** @} */

/******************************************************************************/

/**
 * \defgroup LOCKING_ENV Locking Environment Functions
 * @brief Locking functions used by library which must be provided by the
 * platform firmware.
 * @{
 */

/**
 * @brief Dynamically allocate a lock for synchronization
 *
 * Note: If locking is not supported then this function will always return NULL.
 *
 * @param[in] size	Size(bytes) of the memory block to be allocated
 * @return void *	Pointer to the allocated lock
 */
static inline void *vmsauth_env_alloc_lock(void)
{
	return NULL;
}

/**
 * @brief Dynamically free a lock
 *
 * Note: This function does nothing if lock pointer is NULL.
 *
 * @param[in] lptr	Pointer to lock
 */
static inline void vmsauth_env_free_lock(void *lptr)
{

}

/**
 * @brief Acquire a lock
 *
 * Note: This function does nothing if lock pointer is NULL.
 *
 * @param[in] lptr	Pointer to lock
 */
static inline void vmsauth_env_lock(void *lptr)
{
	/* Do the actual locking if available */
}

/**
 * @brief Release a lock
 *
 * Note: This function does nothing if lock pointer is NULL.
 *
 * @param[in] lptr	Pointer to lock
 */
static inline void vmsauth_env_unlock(void *lptr)
{
	/* Do the actual unlocking if available */
}

/** @} */

/******************************************************************************/

/**
 * \defgroup MATH_ENV Integer Math Environment Functions
 * @brief Basic math functions for 32/64 bit integers to be implemented by the
 * platform firmware.
 * @{
 */

/**
 * @brief 32-bit Division Operation
 *
 * @param[in] dividend
 * @param[in] divisor
 * @return vmsauth_uint32_t
 */
static inline vmsauth_uint32_t vmsauth_env_div32(vmsauth_uint32_t dividend,
						 vmsauth_uint32_t divisor)
{
	return dividend / divisor;
}

/**
 * @brief 32-bit Modulo Operation
 *
 * @param[in] dividend
 * @param[in] divisor
 * @return vmsauth_uint32_t
 */
static inline vmsauth_uint32_t vmsauth_env_mod32(vmsauth_uint32_t dividend,
						 vmsauth_uint32_t divisor)
{
	return dividend % divisor;
}

/** @} */

/******************************************************************************/

/**
 * \defgroup ENDIAN_ENV Endian Conversion Environment Functions
 * @brief Basic math functions for 32/64 bit integers to be implemented by the
 * platform firmware.
 * @{
 */

#define BSWAP16(x)	((((x) & 0x00ff) << 8) | \
			 (((x) & 0xff00) >> 8))

#define BSWAP32(x)	((((x) & 0x000000ff) << 24) | \
			 (((x) & 0x0000ff00) <<  8) | \
			 (((x) & 0x00ff0000) >>  8) | \
			 (((x) & 0xff000000) >> 24))

#define BSWAP64(x)      (((x << 56) & 0xff00000000000000UL) | \
			 ((x << 40) & 0x00ff000000000000UL) | \
			 ((x << 24) & 0x0000ff0000000000UL) | \
			 ((x <<  8) & 0x000000ff00000000UL) | \
			 ((x >>  8) & 0x00000000ff000000UL) | \
			 ((x >> 24) & 0x0000000000ff0000UL) | \
			 ((x >> 40) & 0x000000000000ff00UL) | \
			 ((x >> 56) & 0x00000000000000ffUL))

#if __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__

static inline vmsauth_uint16_t vmsauth_to_le16(vmsauth_uint16_t val)
{
	return val;
}

static inline vmsauth_uint32_t vmsauth_to_le32(vmsauth_uint32_t val)
{
	return val;
}

static inline vmsauth_uint64_t vmsauth_to_le64(vmsauth_uint64_t val)
{
	return val;
}

static inline vmsauth_uint16_t vmsauth_to_be16(vmsauth_uint16_t val)
{
	return BSWAP16(val);
}

static inline vmsauth_uint32_t vmsauth_to_be32(vmsauth_uint32_t val)
{
	return BSWAP32(val);
}

static inline vmsauth_uint64_t vmsauth_to_be64(vmsauth_uint64_t val)
{
	return BSWAP64(val);
}

#elif __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__

static inline vmsauth_uint16_t vmsauth_to_le16(vmsauth_uint16_t val)
{
	return BSWAP16(val);
}

static inline vmsauth_uint32_t vmsauth_to_le32(vmsauth_uint32_t val)
{
	return BSWAP32(val);
}

static inline vmsauth_uint16_t vmsauth_to_be16(vmsauth_uint16_t val)
{
	return val;
}

static inline vmsauth_uint32_t vmsauth_to_be32(vmsauth_uint32_t val)
{
	return val;
}

static inline vmsauth_uint64_t vmsauth_to_le64(vmsauth_uint64_t val)
{
	return val;
}

static inline vmsauth_uint64_t vmsauth_to_be64(vmsauth_uint64_t val)
{
	return val;
}

#else
#error "Unexpected __BYTE_ORDER__"
#endif

/**
 * @brief Convert endianness of 16-bit integer based on parameter
 *
 * @param[in] is_be          Target endianness
 *                           (true: Big-endian, false: Little-endian)
 * @param[in] val            16-bit integer value
 * @return vmsauth_uint16_t  Endian converted value
 */
static inline vmsauth_uint16_t vmsauth_to_xe16(vmsauth_bool_t is_be,
					       vmsauth_uint16_t val)
{
	return is_be ? vmsauth_to_be16(val) : vmsauth_to_le16(val);
}

/**
 * @brief Convert endianness of 32-bit integer based on parameter
 *
 * @param[in] is_be          Target endianness
 *                           (true: Big-endian, false: Little-endian)
 * @param[in] val            32-bit integer value
 * @return vmsauth_uint32_t  Endian converted value
 */
static inline vmsauth_uint32_t vmsauth_to_xe32(vmsauth_bool_t is_be,
					       vmsauth_uint32_t val)
{
	return is_be ? vmsauth_to_be32(val) : vmsauth_to_le32(val);
}

/**
 * @brief Convert endianness of 64-bit integer based on parameter
 *
 * @param[in] is_be          Target endianness
 *                           (true: Big-endian, false: Little-endian)
 * @param[in] val            64-bit integer value
 * @return vmsauth_uint64_t  Endian converted value
 */
static inline vmsauth_uint64_t vmsauth_to_xe64(vmsauth_bool_t is_be,
					       vmsauth_uint64_t val)
{
	return is_be ? vmsauth_to_be64(val) : vmsauth_to_le64(val);
}

/** @} */

/******************************************************************************/

/**
 * \defgroup CONSOLE_ENV Console Environment Functions
 * @brief Console functions for logging purpose to be implemented by the
 * platform firmware.
 * @{
 */

#define __printf(a, b) __attribute__((format(printf, a, b)))

/**
 * @brief Print a formatted string on console
 *
 * @param[in] format	Formatted stdio string
 * @return 0 upon success and negative error (< 0) upon failure
 */
int __printf(1, 2) vmsauth_env_printf(const char *format, ...);

/** @} */

#endif  /* __VMSAUTH_ENV_H__ */
