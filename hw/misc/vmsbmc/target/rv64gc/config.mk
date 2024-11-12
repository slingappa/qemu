#
# SPDX-License-Identifier: BSD-2-Clause
#
# Copyright (c) 2024 Ventana Micro Systems Inc.
#

# Compiler flags
target-genflags-y = -ffreestanding -nostdlib -fno-stack-protector -fno-strict-aliasing
target-genflags-y += -Werror=shadow -Werror=strict-prototypes -Werror=sign-compare
target-genflags-y += -march=rv64gc -mabi=lp64 -mcmodel=medany
target-cppflags-y =
target-cflags-y = -fno-omit-frame-pointer -fno-optimize-sibling-calls
target-cflags-y += -mstrict-align -mno-save-restore
target-ldflags-y =
target-libs-y =

ifeq ($(LLVM),1)
target-genflags-y += --target=riscv64-unknown-elf -Wno-unused-command-line-argument
target-ldflags-y += -fuse-ld=lld
endif
