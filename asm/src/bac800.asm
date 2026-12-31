;
; .bac application loader for ABC800
; Copyright (C) 2026 H. Peter Anvin <hpa@zytor.com>
;

#include "setup800.inc"
#include "run800.inc"

	.globl _start, _end, NEGDATAPTR, ENTRY, LAST_RELOC

	;; Relocator setup code. In order to support saving and
	;; re-loading programs, this must handle being restarted at
	;; either the same or a different address and do the right
	;; thing with the relocations having already been run before.

_start:				; HL points here
	.equ NEGDATAPTR, _start+1 ; _start - <start of data>
	;; Subtract the length of the (added) relocations from this value
	;; so that 0 offset = start of program
	ld bc,0			; Current base address
	ld a,l
	sub c
	ld c,a
	ld a,h
	sbc a,b
	ld b,a
	or c
	jr z,done		; If the relocation delta is zero, done

	push hl
	ld de,reloc_data - _start
	add hl,de
	pop de

#include "relocate.inc"

	; All done, jump to entry point.  A RET will return to BASIC
	; which will execute an END statement.
done:
	.equ ENTRY, done+1	; Relocation here
	jp 0			; Entry relative to start of program
LAST_RELOC:			; Relocation data pointer left here

	; Relocation data follows immediately afterwards
reloc_data:
	; Our internal relocations first
	.byte NEGDATAPTR - _start
	.byte ENTRY - NEGDATAPTR - 2
_end:
	;; Follows: compacted relocations, program,
	;; trailer: 00 00 00 00 FF FB FF = no long variables
