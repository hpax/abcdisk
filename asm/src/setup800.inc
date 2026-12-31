;
; Common setup code for ABC800
; Copyright (C) 2026 H. Peter Anvin <hpa@zytor.com>
;

	.text
	.globl PRGSZ, COMSZ

	.equ BOFA, 65286
	.equ EOFA, 65288
	.equ HEAP, 65290
	.equ BOTM, 65292
	.equ TOPM, 65294
	.equ TOPP, 65296

	.equ SOFTNOCO, 0x0012	; Error routine (A = error number)
	.equ HLBOFA, 0x003B	; LD HL,BOFA
	.equ IXBOFA, 0x003F	; LD IX,BOFA
	.equ HLPROG, 0x0044	; LD HL,BOFA+20 (after header)

	;; First, the ABC800 BAC file header
_header:
	.byte 0x8F		; BASIC II
	.byte 0
	.byte 0x21		; Program flags (meaning unclear)
	.byte 0
PRGSZ:	.word _end + 7		; Adjust to total file length (7 = trailer)
	.word 0			; Scalar variable area size
	.word 0			; Address for scalar variable area
	.word 0			; Variable count
COMSZ:	.word 0			; COMMON area size (memory reserved @ BOTM)
	.word 0			; COMMON declarations checksum
	.word 0			; Address for the first DEF statement
	.word 0			; Address for the first DATA statement
