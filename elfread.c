/*
 * Read a GNU Z80 executable with its static relocations retained.
 * Copyright (C) 2026 H. Peter Anvin <hpa@zytor.com>
 */

#include "elfimage.h"
#include "elf/z80.h"

#define ELF_FILE_LIMIT (64U * 1024 * 1024)
#define NO_REGION ELF_REGIONS

/* Use the ELF layouts for offsets, never host loads of ELF integers. */
#define FIELD16(p, type, field) get16((p) + offsetof(type, field))
#define FIELD32(p, type, field) get32((p) + offsetof(type, field))

struct section {
    unsigned int type, flags, addr, size, link, info, align, entsize;
    unsigned int region;
    const uint8_t *contents;
};

static uint32_t get32(const uint8_t *p)
{
    return (uint32_t)get16(p) | ((uint32_t)get16(p + 2) << 16);
}

static bool within(size_t len, size_t offset, size_t size)
{
    return offset <= len && size <= len - offset;
}

static uint8_t *read_elf_file(FILE *f, const uint8_t magic[SELFMAG], size_t *len)
{
    size_t cap = 4096;
    uint8_t *buf = malloc(cap);

    if (!buf)
        return NULL;

    memcpy(buf, magic, SELFMAG);
    *len = SELFMAG;

    for (;;) {
        size_t count = fread(buf + *len, 1, cap - *len, f);

        *len += count;
        if (*len < cap) {
            if (!ferror(f))
                return buf;
            break;
        }
        if (cap == ELF_FILE_LIMIT + 1) {
            errno = EFBIG;
            break;
        }
        cap = cap == ELF_FILE_LIMIT ? ELF_FILE_LIMIT + 1 : 2 * cap;
        {
            uint8_t *newbuf = realloc(buf, cap);
            if (!newbuf)
                break;
            buf = newbuf;
        }
    }

    free(buf);
    return NULL;
}

static bool read_sections(struct bindata *in, struct elf_image *image,
                          struct section *sections, unsigned int nsections,
                          const uint8_t *buf, size_t len, uint32_t shoff)
{
    unsigned int i;

    for (i = 1; i < nsections; i++) {
        const uint8_t *p = buf + shoff + i * sizeof(Elf32_Shdr);
        struct section *s = sections + i;
        unsigned int offset = FIELD32(p, Elf32_Shdr, sh_offset);
        struct elf_region *region;
        unsigned int end, j;

        s->type = FIELD32(p, Elf32_Shdr, sh_type);
        s->flags = FIELD32(p, Elf32_Shdr, sh_flags);
        s->addr = FIELD32(p, Elf32_Shdr, sh_addr);
        s->size = FIELD32(p, Elf32_Shdr, sh_size);
        s->link = FIELD32(p, Elf32_Shdr, sh_link);
        s->info = FIELD32(p, Elf32_Shdr, sh_info);
        s->align = FIELD32(p, Elf32_Shdr, sh_addralign);
        s->entsize = FIELD32(p, Elf32_Shdr, sh_entsize);
        s->region = NO_REGION;

        if (s->type != SHT_NOBITS) {
            if (!within(len, offset, s->size))
                return false;
            s->contents = buf + offset;
        }

        if (!(s->flags & SHF_ALLOC))
            continue;
        if ((s->type != SHT_PROGBITS && s->type != SHT_NOBITS &&
             s->type != SHT_INIT_ARRAY && s->type != SHT_FINI_ARRAY &&
             s->type != SHT_PREINIT_ARRAY) ||
            (s->flags & SHF_TLS) ||
            ((s->flags & SHF_WRITE) && (s->flags & SHF_EXECINSTR)) ||
            (s->type == SHT_NOBITS && !(s->flags & SHF_WRITE)) ||
            !within(MAX_ADDR, s->addr, s->size) ||
            s->align > 0x8000 || (s->align & (s->align - 1)) ||
            (s->align && (s->addr & (s->align - 1))))
            return false;

        /* Empty sections can still own boundary symbols. */
        s->region = (s->flags & SHF_WRITE) ? ELF_WRITABLE : ELF_RESIDENT;
        if (!s->size)
            continue;
        region = image->region + s->region;
        end = s->addr + s->size;
        if (s->addr < region->start)
            region->start = s->addr;
        if (end > region->mem_end)
            region->mem_end = end;
        if (s->align > region->align)
            region->align = s->align;
        if (s->contents) {
            if (end > region->file_end)
                region->file_end = end;
            memcpy(in->data + s->addr, s->contents, s->size);
        }
        for (j = s->addr; j < end; j++) {
            if (in->isset[j])
                return false;
            in->isset[j] = true;
        }
    }

    for (i = 0; i < ELF_REGIONS; i++) {
        struct elf_region *r = image->region + i;

        if (!r->mem_end)
            r->start = 0;
        r->start &= ~(r->align - 1);
        if (r->file_end < r->start)
            r->file_end = r->start;
    }
    return true;
}

static void add_patch(struct elf_image *image, unsigned int addr,
                      enum elf_patch_type type, unsigned int site,
                      unsigned int target, uint8_t low)
{
    struct elf_patch *patch = image->patches + image->npatches++;

    *patch = (struct elf_patch){ addr, type, site, target, low };
}

static bool read_relocations(struct elf_image *image, const struct section *secs,
                             unsigned int nsections, const char *name)
{
    uint8_t *occupied = calloc(MAX_ADDR, 1);
    unsigned int i;
    bool ok = false;

    image->patches = malloc(MAX_ADDR * sizeof(*image->patches));
    if (!image->patches || !occupied)
        goto out;

    for (i = 1; i < nsections; i++) {
        const struct section *rel = secs + i;
        const struct section *symtab, *site;
        size_t off;

        if (rel->type != SHT_RELA && rel->type != SHT_REL)
            continue;
        if (!rel->info || rel->info >= nsections)
            goto out;
        site = secs + rel->info;
        if (site->region == NO_REGION)
            continue;           /* Debug information is not loaded. */
        if (rel->type != SHT_RELA || rel->entsize != sizeof(Elf32_Rela) ||
            rel->size % rel->entsize || !site->contents ||
            !rel->link || rel->link >= nsections)
            goto out;
        symtab = secs + rel->link;
        if (symtab->type != SHT_SYMTAB || symtab->entsize != sizeof(Elf32_Sym) ||
            symtab->size % symtab->entsize)
            goto out;

        image->retained_relocs = true;
        for (off = 0; off < rel->size; off += rel->entsize) {
            const uint8_t *rp = rel->contents + off;
            uint32_t addr = FIELD32(rp, Elf32_Rela, r_offset);
            uint32_t info = FIELD32(rp, Elf32_Rela, r_info);
            unsigned int sym = ELF32_R_SYM(info), type = ELF32_R_TYPE(info);
            unsigned int target, ndx, width, j;
            const uint8_t *sp;
            int64_t value;

            if (type == R_Z80_NONE)
                continue;
            switch (type) {
            case R_Z80_16:
            case R_Z80_16_BE:
            case R_Z80_WORD0:
            case R_Z80_WORD1:
                width = 2;
                break;
            case R_Z80_24:
                width = 3;
                break;
            case R_Z80_32:
                width = 4;
                break;
            case R_Z80_8:
            case R_Z80_BYTE0:
            case R_Z80_BYTE1:
            case R_Z80_BYTE2:
            case R_Z80_BYTE3:
            case R_Z80_8_PCREL:
            case R_Z80_8_DIS:
                width = 1;
                break;
            default:
                fprintf(stderr, "%s: %s: unsupported Z80 relocation %u at 0x%" PRIx32 "\n",
                        program_name, name, type, addr);
                goto out;
            }

            if (addr < site->addr || !within(site->size, addr - site->addr, width) ||
                sym >= symtab->size / symtab->entsize)
                goto out;
            for (j = 0; j < width; j++) {
                if (occupied[addr + j])
                    goto out;
                occupied[addr + j] = 1;
            }

            if (type == R_Z80_8_DIS)
                continue;
            sp = symtab->contents + sym * symtab->entsize;
            ndx = FIELD16(sp, Elf32_Sym, st_shndx);
            if (ndx == SHN_ABS ||
                (ndx == SHN_UNDEF &&
                 ELF32_ST_BIND(sp[offsetof(Elf32_Sym, st_info)]) == STB_WEAK)) {
                if (type == R_Z80_8_PCREL)
                    image->move_ok = false;
                continue;
            }
            if (!ndx || ndx >= nsections || secs[ndx].region == NO_REGION)
                goto out;
            target = secs[ndx].region;
            if (type == R_Z80_8_PCREL) {
                if (site->region != target)
                    image->split_ok = false;
                continue;
            }
            value = FIELD32(sp, Elf32_Sym, st_value) +
                (int64_t)(int32_t)FIELD32(rp, Elf32_Rela, r_addend);
            if ((width > 2 || type == R_Z80_WORD1 ||
                 type == R_Z80_BYTE2 || type == R_Z80_BYTE3) &&
                (value < 0 || value >= MAX_ADDR))
                image->move_ok = false;
            switch (type) {
            case R_Z80_16_BE:
                add_patch(image, addr, ELF_PATCH_HI, site->region, target, value);
                addr++;
                /* fall through */
            case R_Z80_8:
            case R_Z80_BYTE0:
                add_patch(image, addr, ELF_PATCH_LO, site->region, target, 0);
                break;
            case R_Z80_BYTE1:
                add_patch(image, addr, ELF_PATCH_HI, site->region, target, value);
                break;
            case R_Z80_16:
            case R_Z80_24:
            case R_Z80_32:
            case R_Z80_WORD0:
                add_patch(image, addr, ELF_PATCH_WORD, site->region, target, 0);
                break;
            default:            /* Upper bytes of an in-range Z80 address. */
                break;
            }
        }
    }
    ok = true;

out:
    free(occupied);
    return ok;
}

int read_z80_elf(struct bindata *in, FILE *f)
{
    uint8_t magic[SELFMAG];
    uint8_t *buf = NULL;
    size_t len;
    struct elf_image *image = NULL;
    struct section *sections = NULL;
    uint32_t shoff, entry;
    unsigned int nsections, i;
    const char *error = "invalid or unsupported Z80 ELF executable";
    const char *name = in->filename;

    len = fread(magic, 1, sizeof magic, f);
    if (ferror(f)) {
        error = strerror(errno);
        goto fail;
    }
    if (!is_elf(magic, len))
        goto fail;

    buf = read_elf_file(f, magic, &len);
    if (!buf) {
        error = strerror(errno);
        goto fail;
    }
    if (len < sizeof(Elf32_Ehdr) ||
        buf[EI_CLASS] != ELFCLASS32 || buf[EI_DATA] != ELFDATA2LSB ||
        buf[EI_VERSION] != 1 || FIELD32(buf, Elf32_Ehdr, e_version) != 1 ||
        FIELD16(buf, Elf32_Ehdr, e_ehsize) != sizeof(Elf32_Ehdr) ||
        FIELD16(buf, Elf32_Ehdr, e_type) != ET_EXEC ||
        FIELD16(buf, Elf32_Ehdr, e_machine) != EM_Z80 ||
        (FIELD32(buf, Elf32_Ehdr, e_flags) & EF_Z80_MACH_MSK) != EF_Z80_MACH_Z80)
        goto fail;

    nsections = FIELD16(buf, Elf32_Ehdr, e_shnum);
    shoff = FIELD32(buf, Elf32_Ehdr, e_shoff);
    entry = FIELD32(buf, Elf32_Ehdr, e_entry);
    if (!shoff || nsections < 2 ||
        FIELD16(buf, Elf32_Ehdr, e_shentsize) != sizeof(Elf32_Shdr) ||
        !within(len, shoff, nsections * sizeof(Elf32_Shdr)))
        goto fail;

    sections = calloc(nsections, sizeof(*sections));
    image = calloc(1, sizeof(*image));
    if (!sections || !image) {
        error = "out of memory";
        goto fail;
    }
    for (i = 0; i < ELF_REGIONS; i++) {
        image->region[i].start = MAX_ADDR;
        image->region[i].align = 1;
    }
    sections[0].region = NO_REGION;
    image->split_ok = true;
    image->move_ok = true;
    error = "invalid or unsupported ELF section layout";
    if (!read_sections(in, image, sections, nsections, buf, len, shoff))
        goto fail;
    for (i = 1; i < nsections; i++) {
        const struct section *s = sections + i;

        if (s->region == ELF_RESIDENT && (s->flags & SHF_EXECINSTR) &&
            entry >= s->addr && entry - s->addr < s->size)
            break;
    }
    if (i == nsections) {
        error = "ELF entry point is not in executable code";
        goto fail;
    }
    error = "invalid or unsupported ELF relocation records";
    if (!read_relocations(image, sections, nsections, name))
        goto fail;

    free(sections);
    free(buf);
    in->entrypoint = entry;
    in->origin = image->region[ELF_RESIDENT].start;
    in->elf = image;
    return 0;

fail:
    fprintf(stderr, "%s: %s: %s\n", program_name, name, error);
    if (image)
        free(image->patches);
    free(image);
    free(sections);
    free(buf);
    return -1;
}
