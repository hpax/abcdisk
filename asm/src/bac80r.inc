;;
;; Relocating ABC80 .bac loader loading at BOFA
;; Copyright (C) 2026 H. Peter Anvin <hpa@zytor.com>
;;
;; To load a device driver, move BOFA to the desired address
;; after initialization, and use the CHAIN/NEW option.
;;

#include "setup80.inc"
#include "start80.inc"

	.globl NEG_RELOC_LEN, ENTRY

	ld hl,(BOFA)		; Current BOFA = start of data
	;; Relign BOFA to a 16-byte boundary. This is always possible,
	;; because the leader BASIC line is longer than that.
	ld d,h
	ld a,l
	add a,15
	jr nc,al1
	inc d
al1:	and 0x0F0
	ld e,a
	ld (BOFA),de

	push de			; Save for done
	push de			; Save for relocation

#include "copy80.inc"

set_reloc_len:
	.equ NEG_RELOC_LEN, set_reloc_len+1
	ld hl,0			; Negative (length of relocation data + 1)
	add hl,de		; HL -> relocations-1 = new EOFA

#if ZERO_BSS
	.globl BSSLEN

	push hl			; HL -> data (= BOFA)

	;; Move the remainder of this code and all relocations
	;; upwards to make room for bss
	ld hl,(EOFA)		; EOFA == _end + 2
	ld e,l
	ld d,h
set_bsslen:
	.equ BSSLEN, set_bsslen+1
	ld bc,0
	add hl,bc		; carry <- 0
	ex de,hl
	ld bc,_end + 2 - zb_after_self_move
	lddr
	inc de
	push de
	ret
zb_after_self_move:
	pop bc			; BC -> relocations-1
	;; HL -> old zb_after_self_move-1
	push hl
	sbc hl,bc		; carry = 0 here!
	ld c,l
	ld b,h
	pop hl
	dec de
	lddr
	; DE -> new relocations-1 = new EOFA = byte after BSS-1
	; HL -> old relocations-1 = start of BSS
	; BC -> 0
	push hl
	ldi
	ex de,hl
	scf
	sbc hl,de
	ld c,l
	ld b,h
	pop hl
	dec (hl)		; (HL) was 01h now 00h
	ldir			; Actually clear the bss
	ex de,hl		; HL <- new EOFA

	;; HL -> relocations-1 = new EOFA
#endif

	;;
	;; Move EOFA to the end of our data; the C code will already
	;; have inserted a 01h byte to this address.
	;;
	ld (EOFA),hl
	inc hl			; HL -> relocations
	ld (HEAP),hl
	pop de			; DE -> data (= BOFA)

	;; Relocation delta = load address
	ld c,e
	ld b,d

#include "relocate.inc"

	;; All done, jump to entry point
	;; The stack is all set up for return to CHAIN, NEW or END
done:
	.equ ENTRY, done+1	; relative to BOFA
	ld bc,0
	pop hl			; HL -> load address (= BOFA)
	add hl,bc
	ld de,-1		; Not ON ERROR GOTO
	jp (hl)

#include "end80.inc"
