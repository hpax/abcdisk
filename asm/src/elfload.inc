/*
 * Copyright (C) 2026 H. Peter Anvin <hpa@zytor.com>
 *
 * Loader descriptor: offsets are relative to IX, not absolute addresses.
 * All fields except FLAGS are little-endian words.
 */

#ifndef ELFLOAD_INC
#define ELFLOAD_INC

#define ELF80_RESTART_SIZE	32

#define EL_FLAGS	0
#define EL_CODE		1
#define EL_ENTRY	3
#define EL_INIT		5
#define EL_MEM		7
#define EL_MASK		9
#define EL_ARCHIVE	11
#define EL_LAST_R	13
#define EL_LAST_W	15
#define EL_LINK_R	17
#define EL_LINK_W	19
#define EL_RR		21
#define EL_RW		23
#define EL_WR		25
#define EL_WW		27
#define EL_RUN_R	29
#define EL_RUN_W	31
#define EL_END_W	33
#define EL_SIZE		35

#define EL_DRIVER_BIT	0
#define EL_CATCH_BIT	1
#define EL_RAN_BIT	2
#define EL_FRESH_BIT	3
#define EL_DRIVER	(1 << EL_DRIVER_BIT)
#define EL_CATCH	(1 << EL_CATCH_BIT)

#endif
