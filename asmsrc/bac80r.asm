;;
;; Relocating ABC80 .bac loader loading at BOFA
;;
;; To load a device driver, move BOFA to the desired address
;; after initialization, move EOFA to the same address as BOFA
;; and put a 01h byte at the new EOFA (this does a NEW).
;;
;; To load an application that can be RUN more than once, prepend
;; to the payload data:
;;
;; .defb 0x0b, 0x01, 0x00, 0x84, 0xc7
;; .defw ENTRYPOINT		; Put relocation here
;; .defb 0xce, 0x3a, 0xba, 0x0d, 0x01
;;

	#include "setup80.inc"

_start:
	ld bc,END		; END entry point in BASIC (B = 0!)
	push bc			; Save as return address
	ld hl,(BOFA)		; BOFA = start of data
	push hl			; Save for reloc routine
	ld e,l
	ld d,h
	ld c,(hl)		; First BASIC line = BASIC prefix
	add hl,bc		; Skip prefix

#include "copy80.inc"
	;; Move EOFA to the end of our data
	;; This is probably unnecessary but easy to do
	ld (EOFA),de
	ld a,01h		; Put a terminating 01h byte at EOFA
	ld (de),a

setdelta:
	defc DELTA=setdelta+1
	ld bc,0			; Delta for starting address (0 = start at DE)
	ld a,c
	add e
	ld c,a
	ld a,b
	adc d
	ld b,a

#include "relocate.inc"

	; All done, jump to entry point
	; Note: top of stack is 00C9h -> END, so a RET from the
	; target routine if the same as END.
done:
	defc DENTRY=done+1
	ld bc,DENTRY		; Offset from final address ptr to entry point
	add hl,bc
	jp (hl)
