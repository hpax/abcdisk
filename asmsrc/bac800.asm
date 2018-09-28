;
; .bac application loader for ABC800
;

#include "setup800.inc"

	;; Relocator setup code. In order to support saving and
	;; re-loading programs, this must handle being restarted at
	;; either the same or a different address and do the right
	;; thing with the relocations having already been run before.

_start:				; HL points here
	defc REL1=_start+1
	;; Subtract the length of the (added) relocations from this value
	;; so that 0 offset = start of program
	ld bc,_start - _end	; Current base address
	ld a,l
	sub c
	ld c,a
	ld a,h
	sbc b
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
	defc ENTRY=done+1	; Relocation here
	jp 0			; Entry relative to start of program

	; Relocation data follows immediately afterwards
reloc_data:
	; Our internal relocations first
	defb REL1 - _start
	defb ENTRY - REL1 - 2
_end:
	;; The relocation pointer is at _end - 2, so the first
	;; relocation must be set to 2 + size of relocation data +
	;; offset into program
	defc RELOC_OFFSET=_end - reloc_data

	;; Follows: compacted relocations, program,
	;; trailer: 00 00 00 00 FF FB FF = no long variables
