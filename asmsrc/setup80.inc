	org 0			; This code must be position-independent

	defc END=00C9h		; END routine in BASIC ROM
	defc BOFA=65052
	defc EOFA=65054

	; This is encapsulated in a string expression, but it *has*
	; to be a contiguous BASIC statement
	defb 0xcb		; String expression
	defb '"'
	defb _end - 4		; 4 bytes for the string overhead itself
