/*
 * Pack a linked ELF image for the Z80 BAC loaders.
 * Copyright (C) 2026 H. Peter Anvin <hpa@zytor.com>
 */

#include "elfimage.h"
#include "asm/src/elfload.inc"
#include <asm/obj/bac80elf.h>
#include <asm/obj/bac800elf.h>

static int compare_addr(const void *a, const void *b)
{
    const struct elf_patch *pa = a, *pb = b;

    return (int)pa->addr - (int)pb->addr;
}

static bool append(uint8_t *payload, size_t *len, const void *data, size_t n)
{
    if (n >= MAX_ADDR - *len)
        return false;
    memcpy(payload + *len, data, n);
    *len += n;
    return true;
}

static bool append_byte(uint8_t *payload, size_t *len, uint8_t byte)
{
    return append(payload, len, &byte, 1);
}

/* Pack one source/destination pair, or all patches for a flat driver. */
static bool pack_stream(uint8_t *payload, size_t *len, unsigned int params,
                        unsigned int field, const struct elf_image *image,
                        unsigned int site, unsigned int target,
                        unsigned int start, bool flat)
{
    size_t i, first = *len;
    unsigned int cursor = start;

    for (i = 0; i < image->npatches; i++) {
        const struct elf_patch *p = image->patches + i;
        unsigned int skip;

        if (!flat && (p->site != site || p->target != target))
            continue;
        skip = p->addr - cursor;
        while (skip >= 64) {
            unsigned int units = skip >> 6;

            if (units > 63)
                units = 63;
            if (!append_byte(payload, len, units))
                return false;
            skip -= units << 6;
        }
        if (!append_byte(payload, len, p->type | skip) ||
            (p->type == ELF_PATCH_HI && !append_byte(payload, len, p->low)))
            return false;
        cursor = p->addr + (p->type == ELF_PATCH_WORD);
    }
    if (*len == first)
        return true;
    set16(payload + params + field, first - params);
    return append_byte(payload, len, 0);
}

int elf_bac_payload(struct bindata *in, bool abc800, uint8_t **output,
                    size_t *size, unsigned int *entry)
{
    struct elf_image *image = in->elf;
    const struct elf_region *r = image->region + ELF_RESIDENT;
    const struct elf_region *w = image->region + ELF_WRITABLE;
    unsigned int align = w->align, start = r->start;
    unsigned int init = w->file_end - w->start, mem = w->mem_end - w->start;
    unsigned int code = r->file_end - r->start;
    const uint8_t *loader = abc800 ? bac800elf_bin : bac80elf_bin;
    unsigned int params = abc800 ? bac800elf_SYM_params : bac80elf_SYM_params;
    size_t len = abc800 ? sizeof bac800elf_bin : sizeof bac80elf_bin;
    size_t overhead = abc800 ? 7 : ELF80_RESTART_SIZE + 1;
    uint8_t *payload, *p;
    const char *error;

    if (!image->retained_relocs && !in->elf_pic) {
        error = "no loadable ELF relocations; link with -q (or use --elf-pic)";
        goto fail;
    }
    if (!image->move_ok) {
        error = "ELF contains a relocation that cannot move with the image";
        goto fail;
    }
    if (in->driver) {
        unsigned int file_end = r->file_end, mem_end = r->mem_end;

        if (w->mem_end) {
            if (w->start < start)
                start = w->start;
            if (w->file_end > file_end)
                file_end = w->file_end;
            if (w->mem_end > mem_end)
                mem_end = w->mem_end;
        }
        if (r->align > align)
            align = r->align;
        start &= ~(align - 1);
        code = init = file_end - start;
        mem = mem_end - start;
    } else {
        if (!image->split_ok ||
            (w->mem_end && r->start < w->mem_end && w->start < r->mem_end)) {
            error = "ELF code/rodata and writable data must be independently movable";
            goto fail;
        }
        if (r->align > (abc800 ? 1 : 16)) {
            error = "ELF resident alignment is not supported by this BAC loader";
            goto fail;
        }
    }

    error = "out of memory";
    payload = calloc(MAX_ADDR, 1);
    if (!payload)
        goto fail;
    memcpy(payload, loader, len);
    p = payload + params;
    p[EL_FLAGS] = (in->driver ? EL_DRIVER : 0) | (in->catch ? EL_CATCH : 0);
    set16(p + EL_ENTRY, in->entrypoint - start);
    set16(p + EL_INIT, init);
    set16(p + EL_MEM, mem);
    set16(p + EL_MASK, align - 1);
    set16(p + EL_LINK_R, start);
    set16(p + EL_LINK_W, w->start);
    set16(p + EL_LAST_R, start);
    set16(p + EL_LAST_W, w->start);

    error = "ELF image and relocation tables do not fit in a BAC program";
    qsort(image->patches, image->npatches, sizeof(*image->patches), compare_addr);
    if (!pack_stream(payload, &len, params, EL_RR, image, ELF_RESIDENT,
                     ELF_RESIDENT, start, in->driver))
        goto fail_payload;
    if (!in->driver) {
        if (!pack_stream(payload, &len, params, EL_RW, image, ELF_RESIDENT,
                         ELF_WRITABLE, start, false) ||
            !pack_stream(payload, &len, params, EL_WR, image, ELF_WRITABLE,
                         ELF_RESIDENT, w->start, false) ||
            !pack_stream(payload, &len, params, EL_WW, image, ELF_WRITABLE,
                         ELF_WRITABLE, w->start, false))
            goto fail_payload;
        if (init) {
            set16(p + EL_ARCHIVE, len - params);
            if (!append(payload, &len, in->data + w->start, init))
                goto fail_payload;
        }
        /* The compacted ABC80 file starts on a 16-byte boundary. */
        len = (len + r->align - 1) & ~(r->align - 1);
    }
    if (len >= MAX_ADDR)
        goto fail_payload;
    set16(p + EL_CODE, len - params);
    if (!append(payload, &len, in->data + start, code) ||
        len + overhead >= MAX_ADDR || mem >= MAX_ADDR)
        goto fail_payload;
    if (in->driver && !abc800 && len + overhead + mem - code + align >= MAX_ADDR)
        goto fail_payload;

    *output = payload;
    *size = len;
    if (entry)
        *entry = ELF80_RESTART_SIZE + bac80elf_SYM__start;
    return 0;

fail_payload:
    free(payload);
fail:
    fprintf(stderr, "%s: %s\n", program_name, error);
    return -1;
}
