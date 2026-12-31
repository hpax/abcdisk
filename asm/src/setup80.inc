; Copyright (C) 2026 H. Peter Anvin <hpa@zytor.com>

	.text			; This code must be position-independent

	.equ END, 0x00C9		; END routine in BASIC ROM
	.equ RLINEo, 0x0D71	; Run line in BASIC ROM (11273)
	.equ RLINEn, 0x0D6F	; Run line in BASIC ROM (9913)
	.equ CHAINPTR, 0x0E64	; Pointer to CHAIN
	.equ BOFA, 65052
	.equ EOFA, 65054
	.equ HEAP, 65056
	.equ ONERR, 65076	; Target for ON ERROR GOTO
