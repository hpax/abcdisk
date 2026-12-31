;;
;; ABC80 .bac loader loading at a fixed address
;;

#include "setup80.inc"
#include "start80.inc"

	.globl LOAD, ENTRY

set_load_addr:
	.equ LOAD, set_load_addr+1
	ld de,0			; Load address
	ld hl,(BOFA)		; Source address

#include "copy80.inc"

	;; All done, jump to entry point
	;; The stack is all set up for return to CHAIN, NEW or END
done:
	.equ ENTRY, done+1	; Entry point address
	jp 0

#include "end80.inc"
