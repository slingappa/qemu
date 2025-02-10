# SPDX-License-Identifier: BSD-2-Clause
#
# Copyright (c) 2025 Ventana Micro Systems Inc.
#

# Compiler flags
target-genflags-y  = -ffreestanding -nostdlib
target-genflags-y += -fno-stack-protector -fno-strict-aliasing
target-genflags-y += -Werror=shadow -Werror=strict-prototypes
target-genflags-y += -Werror=sign-compare
target-genflags-y += -march=rv32gc -mabi=ilp32 -mcmodel=medany

target-cppflags-y =

target-cflags-y  = -fno-omit-frame-pointer -fno-optimize-sibling-calls
target-cflags-y += -mstrict-align -mno-save-restore

target-ldflags-y =
target-libs-y =

ifeq ($(LLVM), 1)
target-genflags-y += --target=riscv32-unknown-elf
target-genflags-y += -Wno-unused-command-line-argument
target-ldflags-y += -fuse-ld=lld
endif
