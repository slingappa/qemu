/*
 * RISC-V zibi extension tests.
 *
 * Copyright (c) Qualcomm Technologies, Inc. and/or its subsidiaries.
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

	.option norvc
	.text

	.global _start

_start:
	lla	t0, trap
	csrw	mtvec, t0

	li	s0, 7

	/*
	 * This is "beqi s0, 7, 12".  "12" is a 3 insn offset,
	 * i.e. the "_continue" label (we need to count the
	 * current insn too).
	 */
	.word 0x00742663
	li	a0, 1
	j	_exit

_continue:
	/*
	 * This is "bnei s0, 5, 12".  Likewise, "12" is a 3
	 * insn offset, i.e. the "_pass" label.
	 */
	.word 0x00543663
	li	a0, 1
	j	_exit

_pass:
	li	a0, 0
	j	_exit

trap:
	# Any trap is a fail code 1
	li	a0, 1

/* Exit through the semihosting SYS_EXIT_EXTENDED call with a0 as the code. */
_exit:
	la	a1, semiargs
	li	t0, 0x20026	/* ADP_Stopped_ApplicationExit */
	sd	t0, 0(a1)
	sd	a0, 8(a1)
	li	a0, 0x20	/* TARGET_SYS_EXIT_EXTENDED */
	.balign	16
	slli	zero, zero, 0x1f
	ebreak
	srai	zero, zero, 0x7
	j	.

	.data
	.balign	8
semiargs:
	.space	16
