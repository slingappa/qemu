# SPDX-License-Identifier: BSD-2-Clause
#
# Copyright (c) 2025 Ventana Micro Systems Inc.
#

# Compiler flags
target-genflags-y  = -Werror=shadow -Werror=strict-prototypes
target-genflags-y += -Werror=sign-compare -Wwrite-strings -Wempty-body
target-genflags-y += -Wmissing-format-attribute -Wmissing-prototypes
target-cppflags-y =
target-cflags-y =
target-ldflags-y =
target-libs-y =

ifeq ($(LLVM), 1)
target-ldflags-y += -fuse-ld=lld
endif

# Enable build options
# BUILD_DEBUG = y
BUILD_TESTS = y
