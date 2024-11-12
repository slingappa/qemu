/*
 * SPDX-License-Identifier: BSD-2-Clause
 *
 * Copyright (c) 2024 Ventana Micro Systems Inc.
 */

#include "qemu/osdep.h"
#include "exec/cpu-common.h"
#include "qemu/log.h"
#include "vmsbmc_env.h"

#define DPRINTF printf

static int vprintf2(const char *format, va_list arg_list)
    __attribute__ ((format (gnu_printf, 1, 0)));

static int vprintf2(const char *format, va_list arg_list)
{
    char buff[512];
    int b = vsnprintf(buff, sizeof(buff), format, arg_list);
    fwrite(buff, sizeof(char), b, stdout);
    return b;
}

int vmsbmc_env_printf(const char *format, ...)
{
    int ret;
    va_list arg_list;
    va_start(arg_list, format);
    ret = vprintf2(format, arg_list);
    va_end(arg_list);
    return ret;
}

void *vmsbmc_env_zalloc(vmsbmc_size_t size)
{
    void *ptr = calloc(size, 1);

    return ptr;
}

void vmsbmc_env_free(void *ptr)
{
    free(ptr);
}
