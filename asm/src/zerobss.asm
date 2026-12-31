;;;
;;; .bss clear routine to be put at the start of the bss
;;;

	defc SET_EOFA=1
	
	defc EOFA=65054
	defc HEAP=65056

_zerobss:			; HL must point here
	defc bsslen=_zerobss+1	; bss length
	ld bc,0			; 01 xx xx
	push de			; Possible argument to entry point
	push hl
	ld e,l
	ld d,h
	add hl,bc
	ex de,hl
	push bc
	ld bc,_zerobss_end - _zerobss
	ldir
	ld hl,_zerobss_cont - _zerobss_end
	add hl,de
	jp (hl)

_zerobss_cont:
	pop bc
	pop hl
	ld e,l
	ld d,h
	inc de
	dec (hl)		; (HL)=01h -> 00h
	ldir

	if SET_EOFA
	ld (EOFA),hl
	;; This address already set to 01h due to copy from LD BC,...
	inc hl
	ld (HEAP),hl
	endif

	pop de

done:
	defc ENTRY=done+1
	jp 0
_zerobss_end:
