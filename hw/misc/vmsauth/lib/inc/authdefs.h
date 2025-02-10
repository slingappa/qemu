/* SPDX-License-Identifier: BSD-2-Clause */
/*
 * Copyright (c) 2025 Ventana Micro Systems Inc.
 */

#ifndef __AUTH_DEFS_H__
#define __AUTH_DEFS_H__

#undef  __packed
#define __packed                __attribute__((packed))

#undef  __noreturn
#define __noreturn              __attribute__((noreturn))

#undef  __aligned
#define __aligned(x)            __attribute__((aligned(x)))

#undef  __always_inline
#define __always_inline  inline __attribute__((always_inline))

#ifndef __has_builtin
#define __has_builtin(...) 0
#endif

#undef  offsetof
#if __has_builtin(__builtin_offsetof)
#define offsetof(TYPE, MEMBER) __builtin_offsetof(TYPE, MEMBER)
#elif defined(__compiler_offsetof)
#define offsetof(TYPE, MEMBER) __compiler_offsetof(TYPE, MEMBER)
#else
#define offsetof(TYPE, MEMBER) ((rpmi_size_t) &((TYPE *)0)->MEMBER)
#endif

#ifndef container_of
#define container_of(ptr, type, member) ({			\
	const typeof(((type *)0)->member) * __mptr = (ptr);	\
	(type *)((char *)__mptr - offsetof(type, member)); })
#endif

#ifndef ARRAY_SIZE
#define ARRAY_SIZE(x)  (sizeof(x) / sizeof((x)[0]))
#endif

#if defined(VMSAUTH_DEBUG)

/*
 * Normal print with default Background when used directly
 * without escape sequence and colour'ed renditions.
 */
#define PR_NORM(fmt, args...)	vmsauth_env_printf(fmt, ##args)

/* Define Common Print Prefix */
#define VMSAUTH_P  "\n  VMSAUTH: %21s(): %03u "

#define VMSAUTH_I  "\e[43m" VMSAUTH_P	/* Info  : Background - Orange */
#define VMSAUTH_E  "\e[41m" VMSAUTH_P	/* Error : Background - Red */

#define PR_INFO(fmt, args...)	PR_NORM(VMSAUTH_I fmt "\e[0m",		\
					__func__, __LINE__, ##args)

/*
 * Error with NO newline.
 * Use internally / when not immediately returning from API.
 */
#define PR_ERRN(fmt, args...)	PR_NORM(VMSAUTH_E fmt "\e[0m",		\
					__func__, __LINE__, ##args)

/*
 * Error with newline. Use thoughtfully.
 * Use when immediately returning from API.
 */
#define PR_ERRR(fmt, args...)	do {					\
					PR_ERRN(fmt, ##args);		\
					PR_NORM("\n");			\
				} while (0)

#else  /* !defined(VMSAUTH_DEBUG) */

#define PR_NORM(fmt, args...)
#define PR_INFO(fmt, args...)
#define PR_ERRN(fmt, args...)
#define PR_ERRR(fmt, args...)

#endif /* !defined(VMSAUTH_DEBUG) */

#endif /* __AUTH_DEFS_H__ */
