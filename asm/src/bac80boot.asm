/*
 * Compact the BASIC string blocks and install the restart entry.
 * Copyright (C) 2026 H. Peter Anvin <hpa@zytor.com>
 */

#include "setup80.inc"
#include "start80.inc"

	.globl ENTRY

	ld hl,(BOFA)
	push hl
	ld bc,15
	add hl,bc
	ld a,l
	and 0xf0
	ld l,a
	ld (BOFA),hl
	ld d,h
	ld e,l
	pop hl

#include "copy80.inc"

	ld (HEAP),de
	dec de
	ld (EOFA),de
	ld hl,(BOFA)
	push hl
	ld bc,5			; CALL operand in the restart line
	add hl,bc
	ex (sp),hl
	.equ ENTRY, . + 1
	ld de,0			; Entry offset from BOFA
	add hl,de
	ex de,hl
	pop hl
	ld (hl),e
	inc hl
	ld (hl),d
	ex de,hl
	ld de,-1
	jp (hl)

#include "end80.inc"
