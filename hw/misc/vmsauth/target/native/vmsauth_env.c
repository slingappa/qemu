// SPDX-License-Identifier: BSD-2-Clause
/*
 * Copyright (c) 2025 Ventana Micro Systems Inc.
 */

#include "stdio.h"
#include "stdarg.h"

#include "vmsauth_env.h"

int vmsauth_env_printf(const char *format, ...)
{
	va_list args;
	char bfr[512];
	int bytes_written;

	va_start(args, format);

	bytes_written = vsnprintf(bfr, sizeof(bfr), format, args);
	fwrite(bfr, sizeof(char), bytes_written, stdout);

	va_end(args);

	return bytes_written;
}
