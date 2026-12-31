;;
;; Copyright (C) 2026 H. Peter Anvin <hpa@zytor.com>
;;
;; BASIC byte prefix to invoke the loader.  On return try to execute
;; a CHAIN, which will fail if the filename is invalid; at that point
;; ON ERROR GOTO will point to END.  If desired the ON ERROR GOTO
;; pointer at FF42h can be pointed to a different chunk of BASIC
;; bytecode instead; to override the CHAIN string even if valid
;; use RST 10h to trigger an error instead of returning.
;;
;; The filename string (if valid) should be padded with CR.
;;
	.globl b_chainstr

_basic:
	.byte 133		; ON ERROR GOTO
b1:	.word b_end-b1-1
	.byte 221 + 11		; PUSH int 11
	.byte 209		; Function call, 1 parameter
	.byte 25			; SYS()		SYS(11) = BOFA
	.byte 199		; PUSH int
	.word _start
	.byte 156		; + int
	.byte 209		; Function call, 1 parameter
	.byte 23			; CALL()
	.byte 184		; End int expression
	.byte 134, 11		; CHAIN
	.byte 203, 16		; String, 16 bytes
b_chainstr:
	.ascii ":CHAINFILE:HERE:"	; This is an invalid filename
	.byte 185		; End string expression (executes CHAIN)
b_end:
	.byte 146		; END
