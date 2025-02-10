/* SPDX-License-Identifier: BSD-2-Clause */
/*
 * Copyright (c) 2025 Ventana Micro Systems Inc.
 */

#ifndef __VMSAUTH_TYPES_H__
#define __VMSAUTH_TYPES_H__

/******************************************************************************/

/**
 * \defgroup BASIC_TYPES_DEFINES Basic Data Types & Defines
 * @brief Basic data types and defines.
 * @{
 */
typedef char			vmsauth_int8_t;
typedef unsigned char		vmsauth_uint8_t;

typedef short			vmsauth_int16_t;
typedef unsigned short		vmsauth_uint16_t;

typedef int			vmsauth_int32_t;
typedef unsigned int		vmsauth_uint32_t;

#if __SIZEOF_LONG__ == 8
typedef long			vmsauth_int64_t;
typedef unsigned long		vmsauth_uint64_t;
#elif __SIZEOF_LONG__ == 4
typedef long long		vmsauth_int64_t;
typedef unsigned long long	vmsauth_uint64_t;
#else
#error "Unexpected __SIZEOF_LONG__"
#endif

typedef int			vmsauth_bool_t;
typedef unsigned long		vmsauth_uintptr_t;
typedef unsigned long		vmsauth_size_t;
typedef long			vmsauth_ssize_t;

#ifndef true
#define true			1
#endif
#ifndef false
#define false			0
#endif
#ifndef NULL
#define NULL			((void *)0)
#endif

/** @} */

#endif /* __VMSAUTH_TYPES_H__ */
