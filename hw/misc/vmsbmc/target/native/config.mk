#
# SPDX-License-Identifier: BSD-2-Clause
#
# Copyright (c) 2024 Ventana Micro Systems Inc.
#

# Compiler flags
target-genflags-y = -Werror=shadow -Werror=strict-prototypes -Werror=sign-compare
target-cppflags-y =
target-cflags-y =
target-ldflags-y =
target-libs-y =

ifeq ($(LLVM),1)
target-ldflags-y += -fuse-ld=lld
endif

# Enable build options
VMSBMC_TEST = y
VMSBMC_DEBUG = y
