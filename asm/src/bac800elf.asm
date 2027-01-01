/*
 * ELF BAC loader for ABC800.
 * Copyright (C) 2026 H. Peter Anvin <hpa@zytor.com>
 */

#include "setup800.inc"
#include "run800.inc"

	.globl _start, _end

_start:				; BASIC supplies HL = _start
	ld de,-1
	push de
	ld de,params - _start
	add hl,de
	push hl
	pop ix

#define ELF_ABC800 1
#include "elfrun.inc"
_end:
