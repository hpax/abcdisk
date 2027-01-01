/*
 * Shared position-independent ELF application and driver runtime.
 * Copyright (C) 2026 H. Peter Anvin <hpa@zytor.com>
 */

#include "elfload.inc"

	/* Use the alternate registers to branch without losing arguments. */
	.macro invoke target
	exx
	push ix
	pop de
	ld hl,.L_return\@ - params
	add hl,de
	push hl
	ld hl,\target - params
	add hl,de
	push hl
	exx
	ret
.L_return\@:
	.endm

	.macro jump target
	exx
	push ix
	pop de
	ld hl,\target - params
	add hl,de
	push hl
	exx
	ret
	.endm

	.macro address field
	ld e,(ix+\field)
	ld d,(ix+\field+1)
	push ix
	pop hl
	add hl,de
	.endm

	.macro store_hl field
	ld (ix+\field),l
	ld (ix+\field+1),h
	.endm

	.macro apply field, site, next, previous
	ld l,(ix+\next)
	ld h,(ix+\next+1)
	ld c,(ix+\previous)
	ld b,(ix+\previous+1)
	or a
	sbc hl,bc
	ld a,l
	or h
	jr z,.L_skip\@
	ld c,l
	ld b,h
	address \field
	ld a,d
	or e
	jr z,.L_skip\@
	ld e,(ix+\site)
	ld d,(ix+\site+1)
	invoke reloc
.L_skip\@:
	.endm

	bit EL_DRIVER_BIT,(ix+EL_FLAGS)
	jr nz,.L_driver
	jump .L_app

.L_driver:
	bit EL_RAN_BIT,(ix+EL_FLAGS)
	jr z,.L_install
	jump .L_return
.L_install:
#if ELF_ABC800
	ld hl,(HEAP)
	ld de,(BOTM)
	or a
	sbc hl,de
	jr nc,.L_above_bottom
	ld hl,0
.L_above_bottom:
	add hl,de
#else
	address EL_CODE
#endif
	invoke .L_align
	jr nc,.L_driver_aligned
	jump .L_fail
.L_driver_aligned:
	store_hl EL_RUN_R
	store_hl EL_RUN_W
	invoke .L_check_space
	jr nc,.L_driver_fits
	jump .L_fail
.L_driver_fits:
	store_hl EL_END_W
	address EL_CODE
	ld e,(ix+EL_RUN_R)
	ld d,(ix+EL_RUN_R+1)
	ld c,(ix+EL_INIT)
	ld b,(ix+EL_INIT+1)
#if ELF_ABC800
	ldir
#else
	;; Alignment may shift the compacted driver up, into overlapping data.
	add hl,bc
	dec hl
	ex de,hl
	add hl,bc
	dec hl
	ex de,hl
	lddr
#endif
	set EL_FRESH_BIT,(ix+EL_FLAGS)
	apply EL_RR, EL_RUN_R, EL_RUN_R, EL_LAST_R
	res EL_FRESH_BIT,(ix+EL_FLAGS)
	invoke .L_clear_bss
	ld l,(ix+EL_END_W)
	ld h,(ix+EL_END_W+1)
#if ELF_ABC800
	ld (BOTM),hl
#else
	ld (hl),1		; Empty BASIC program above the installed driver
	ld (BOFA),hl
	ld (EOFA),hl
	inc hl
#endif
	ld (HEAP),hl
	jump .L_enter

.L_app:
	address EL_CODE
	store_hl EL_RUN_R
	ld hl,(HEAP)
#if !ELF_ABC800
	;; An error during this run still owns the space below the current HEAP.
	pop de
	push de
	ld a,d
	and e
	inc a
	jr z,.L_new_workspace
	bit EL_RAN_BIT,(ix+EL_FLAGS)
	jr z,.L_new_workspace
	ld e,(ix+EL_END_W)
	ld d,(ix+EL_END_W+1)
	or a
	sbc hl,de
	jr c,.L_new_workspace
	ld l,(ix+EL_LAST_W)
	ld h,(ix+EL_LAST_W+1)
	store_hl EL_RUN_W
	jr .L_init_app
.L_new_workspace:
	ld hl,(HEAP)
#endif
	invoke .L_align
	jr nc,.L_app_aligned
	jump .L_fail
.L_app_aligned:
	store_hl EL_RUN_W
	invoke .L_check_space
	jr nc,.L_app_fits
	jump .L_fail
.L_app_fits:
	store_hl EL_END_W
	ld (HEAP),hl
.L_init_app:
	apply EL_RR, EL_RUN_R, EL_RUN_R, EL_LAST_R
	apply EL_RW, EL_RUN_R, EL_RUN_W, EL_LAST_W
	ld l,(ix+EL_RUN_R)
	ld h,(ix+EL_RUN_R+1)
	store_hl EL_LAST_R
	ld l,(ix+EL_RUN_W)
	ld h,(ix+EL_RUN_W+1)
	store_hl EL_LAST_W

	ld c,(ix+EL_INIT)
	ld b,(ix+EL_INIT+1)
	ld a,b
	or c
	jr nz,.L_copy_init
	jump .L_zero
.L_copy_init:
	address EL_ARCHIVE
	ld e,(ix+EL_RUN_W)
	ld d,(ix+EL_RUN_W+1)
	ldir
	set EL_FRESH_BIT,(ix+EL_FLAGS)
	apply EL_WR, EL_RUN_W, EL_RUN_R, EL_LINK_R
	apply EL_WW, EL_RUN_W, EL_RUN_W, EL_LINK_W
	res EL_FRESH_BIT,(ix+EL_FLAGS)
.L_zero:
	invoke .L_clear_bss
#if !ELF_ABC800
	bit EL_CATCH_BIT,(ix+EL_FLAGS)
	jr z,.L_enter
	ld hl,(BOFA)
	ld (ONERR),hl
#endif
.L_enter:
	set EL_RAN_BIT,(ix+EL_FLAGS)
	ld l,(ix+EL_RUN_R)
	ld h,(ix+EL_RUN_R+1)
	ld e,(ix+EL_ENTRY)
	ld d,(ix+EL_ENTRY+1)
	add hl,de
	pop de
	jp (hl)

.L_fail:
#if ELF_ABC800
	pop de
	ld a,201		; Out of memory
	jp SOFTNOCO
#endif
.L_return:
	pop de
	ret

	;; Round HL up to the workspace alignment; carry means overflow.
.L_align:
	ld c,(ix+EL_MASK)
	ld b,(ix+EL_MASK+1)
	add hl,bc
	ret c
	ld a,c
	cpl
	and l
	ld l,a
	ld a,b
	cpl
	and h
	ld h,a
	ret

	;; HL = candidate base. Return the end in HL and carry if space is short.
.L_check_space:
	ld c,(ix+EL_MEM)
	ld b,(ix+EL_MEM+1)
	add hl,bc
	ret c
#if ELF_ABC800
	;; Also protect the program file if the stack is not below it.
	push hl
	ld de,(BOFA)
	ex de,hl
	or a
	sbc hl,de
	pop hl
	ret c
#endif
	push hl
	ex de,hl
	ld hl,-32		; Leave room below the current Z80 stack
	add hl,sp
	or a
	sbc hl,de
	pop hl
	ret

.L_clear_bss:
	ld l,(ix+EL_MEM)
	ld h,(ix+EL_MEM+1)
	ld e,(ix+EL_INIT)
	ld d,(ix+EL_INIT+1)
	or a
	sbc hl,de
	ret z
	ld c,l
	ld b,h
	ld l,(ix+EL_RUN_W)
	ld h,(ix+EL_RUN_W+1)
	add hl,de
	ld (hl),0
	dec bc
	ld a,b
	or c
	ret z
	ld e,l
	ld d,h
	inc de
	ldir
	ret

#define ELF_RELOC_EMBEDDED 1
#include "reloc2.asm"

	.globl params
params:
	.space EL_SIZE
