;
; .bac relocator for ABC800
;

	defc BOFA=65286
	defc EOFA=65288
	defc HEAP=65290
	defc BOTM=65292
	defc TOPM=65294
	defc TOPP=65296

	defc HLBOFA=003Bh	; LD HL,BOFA
	defc IXBOFA=003Fh	; LD IX,BOFA
	defc HLPROG=0044h	; LD HL,BOFA+20 (after header)

	defc ENTRY=0		; Placeholder: entrypoint (vs _start)

	;; First, the ABC800 BAC file header
_header:
	defb 8Fh		; BASIC II
	defb 0
	defb 21h		; Program flags (meaning unclear)
	defb 0
PRGSZ:	defw _end + 7		; Adjust to total file length (7 = trailer)
	defw 0			; Scalar variable area size
	defw 0			; Address for scalar variable area
	defw 0			; Variable count
COMSZ:	defw 0			; COMMON area size (memory reserved @ BOTM)
	defw 0			; COMMON declarations checksum
	defw 0			; Address for the first DEF statement
	defw 0			; Address for the first DATA statement

	;; BASIC bytecode to invoke _start The GOSUB allows the
	;; assembly program to hijack the BASIC flow of control if it
	;; would want to; the BASIC return instruction pointer is
	;; found at offset +4 of the value in SPSAV = FF45h
_basic:
	defb 130		; GOSUB
	defw 1+1		; Skip 1 byte
	defb 146		; END
	defb 221 + 11		; PUSH int 11
	defb 209		; Function call, 1 parameter
	defb 25			; SYS()		SYS(11) = BOFA
	defb 221 + _start	; PUSH int _start
	defb 156		; + int
	defb 209		; Function call, 1 parameter
	defb 23			; CALL()
	defb 184		; POP int (end expression)
	defb 160		; RETURN

	;; Relocator code. In order to support saving and re-loading
	;; programs, this must handle being restarted at either the
	;; same or a different address and do the right thing with
	;; the relocations having already been run before.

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

	;; BC =  relocation delta
	;; DE -> data (initially _start)
	;; HL -> relocations

reloc:
	ld a,(hl)
	cp 80h			; JR doesn't support testing the sign bit
	jr nc,reloc_large

	; Apply relocation: HL += 1, DE += A, (DE) += BC, DE += 2
reloc_apply:
	inc hl

	add e
	ld e,a
	jr nc,nocarry
	inc d
nocarry:

	ld a,(de)
	add c
	ld (de),a
	inc de
	ld a,(de)
	adc b
	ld (de),a
	inc de
	jr reloc

	; Large jump (> 127 bytes) or end
	; 80h = END, 81-FFh are large jump biased by 8100h in *bigendian* order
reloc_large:
	sub 81h
	jr c,done
	inc hl
	add d
	ld d,a
	ld a,(hl)
	jr reloc_apply

	; All done, jump to entry point.  A RET will return to BASIC
	; which will execute an END statement.
done:
	defc REL2=done+1	; Relocation here
	jp ENTRY		; Entry relative to start of program

	; Relocation data follows immediately afterwards
reloc_data:
	; Our internal relocations first
	defb REL1 - _start
	defb REL2 - REL1 - 2
_end:
	;; The relocation pointer is at _end - 2, so the first
	;; relocation must be set to 2 + size of relocation data +
	;; offset into program

	;; Follows: compacted relocations, program,
	;; trailer: 00 00 00 00 FF FB FF = no long variables
