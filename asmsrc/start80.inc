;;; -*- asm -*-
;;;
;;; Common initialization code and chaining setup for ABC80. If an
;;; invalid string starting with : is set up as the chained string
;;; (this is set up in the prefix by bin2abc) then call END instead.
;;;
;;; This sets up everything on the stack so that this is not dependent
;;; on the program still being there on exit; a simple RET will do the
;;; right thing here.
;;;

	pop hl			; Return address
	pop hl			; P-code position
	inc hl			; Skip end of integer statement
	inc hl			; Skip string constant opcode
	inc hl			; Skip string constant quotation mark
	ld c,(hl)		; String length
	inc hl
	ld de,END
	ld a,(hl)		; First character in string
	cp a,':'		; Invalid filename
	jr z,gotretn		; Return to END

	;; We want to chain...

	;; HL = string
	;; C = string length
	inc c			; Copy the statement trailer too for simplicity
	inc c

	;; Make space on the stack
	ex de,hl
	xor a
	ld b,a
	ld l,a
	ld h,a
	sbc hl,bc
	add hl,sp
	ld sp,hl		; Make space for chain string on stack
	ex de,hl

	;; Stack frame for the CHAIN routine
	push bc			; String length
	push de			; String address
	push bc			; Bytes occupied on the stack

	ldir

	ld de,(CHAINPTR)	; Pointer to the CHAIN routine
	inc de			; Skip RST 56h (eval expression, already done)
gotretn:
	push de			; Return address
