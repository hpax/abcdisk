;;;
;;; Shim to set ON ERROR GOTO to restart program.
;;; The restart stub already set DE to ERRCODE (-1 for no error = after RUN.)
;;;
	include "setup80.inc"

_onerrshim:
	ld hl,(BOFA)
	ld (ONERR),hl
