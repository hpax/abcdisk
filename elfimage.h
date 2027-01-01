/*
 * Copyright (C) 2026 H. Peter Anvin <hpa@zytor.com>
 */

#ifndef ELFIMAGE_H
#define ELFIMAGE_H

#include "bin2abc.h"
#include "elf/elf32.h"

#define ELF_RESIDENT 0
#define ELF_WRITABLE 1
#define ELF_REGIONS  2

enum elf_patch_type {
    ELF_PATCH_LO = 0x40,
    ELF_PATCH_WORD = 0x80,
    ELF_PATCH_HI = 0xc0,
};

struct elf_region {
    unsigned int start, file_end, mem_end, align;
};

struct elf_patch {
    uint16_t addr;
    uint8_t type, site, target, low;
};

struct elf_image {
    struct elf_region region[ELF_REGIONS];
    struct elf_patch *patches;
    size_t npatches;
    bool retained_relocs;
    bool split_ok;
    bool move_ok;
};

int read_z80_elf(struct bindata *in, FILE *f);
int elf_bac_payload(struct bindata *in, bool abc800, uint8_t **payload,
		    size_t *size, unsigned int *entry);

static inline bool is_elf(const uint8_t *buf, size_t len)
{
    if (len < SELFMAG)
	return false;

    return !memcmp(buf, ELFMAG, SELFMAG);
}

#endif
