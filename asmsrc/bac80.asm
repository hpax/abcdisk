;;
;; ABC80 .bac loader loading ad a fixed address
;;

#include "setup80.inc"

_start:
	ld bc,END		; END address in BASIC
	push bc			; Push on stack as return address

	ld hl,(BOFA)
	ld c,(hl)		; BC <- length of BASIC prefix (B = 0 here)
	add hl,bc

set_load_addr:
	defc LOAD=set_load_addr+1
	ld de,0			; Load address

#include "copy80.inc"

done:
	defc ENTRY=done+1	; Entry point address
	jp 0

#include "end80.inc"
