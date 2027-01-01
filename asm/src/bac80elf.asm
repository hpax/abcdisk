/*
 * Restartable ELF BAC loader for ABC80, entered after compaction.
 * Copyright (C) 2026 H. Peter Anvin <hpa@zytor.com>
 */

#include "setup80.inc"
#include "elfload.inc"

	.globl _start

_start:
	push de			; BASIC ERRCODE, or -1 on the initial run
	ld hl,(BOFA)
	ld de,ELF80_RESTART_SIZE + params - _start
	add hl,de
	push hl
	pop ix

#define ELF_ABC800 0
#include "elfrun.inc"
