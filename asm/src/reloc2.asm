;; Multi-type Z80 code relocation
;; Copyright (C) 2026 H. Peter Anvin <hpa@zytor.com>
;;
;; BC = relocation delta, DE = starting cursor, HL = relocation records
;; IX points to the loader descriptor. EL_FRESH_BIT keeps the table immutable.
;; Returns to the caller; clobbers AF, DE and HL.
;;
;; Relocation data is encoded as:
;; ttssssss
;;
;; tt is one of:
;; 00: skip ssssss << 6, if zero, end of data
;; Otherwise, advance DE by ssssss bytes and:
;;
;; 01: low 8-bit relocation
;; 10: 16-bit relocation, DE += 1
;; 11: high 8-bit relocation; the low byte of the address follows
;;

#include "elfload.inc"

	.text
	.globl reloc
#ifndef ELF_RELOC_EMBEDDED
	.globl _start
_start:
#endif
reloc:
.L_record:
	ld a,(hl)
	inc hl

	push hl
	ld h,a
	ld l,0
	and 0x3f
	cp h
	jr z,.L_longskip

	;; Add skip value to DE
	add a,e
	ld e,a
	ld a,d
	adc a,l
	ld d,a

	add hl,hl
	jr nc,.L_lo8
	add hl,hl
	jr c,.L_hi8

	;; 16-bit relocation
	pop hl

.L_16bit:
	ld a,(de)
	add a,c
	ld (de),a
	inc de
.L_lowbyte:			; Also used by the hi8 code
	ld a,(de)
	adc a,b
	ld (de),a
	jr .L_record

	;; 8-bit low byte
.L_lo8:
	pop hl
	ld a,(de)
	add a,c
	ld (de),a
	jr .L_record

	;; 8-bit high byte
.L_hi8:
	; Similar to a 16-bit relocation, except the low byte of the
	; addend is in the relocation record buffer, not in the data
	pop hl
	ld a,(hl)
	add a,c
	bit EL_FRESH_BIT,(ix+EL_FLAGS) ; BIT preserves the carry
	jr nz,.L_hi8_next
	ld (hl),a		; Save the modified low-byte addend
.L_hi8_next:
	inc hl
	jr .L_lowbyte

.L_longskip:
	srl h
	rr l
	srl h
	rr l
	add hl,de
	ex de,hl
	pop hl
	and a			; Was it zero all along?
	jr nz,.L_record		; No, keep going

	ret
