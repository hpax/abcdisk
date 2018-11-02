#include "bin2abc.h"
#include "asmsrc/bac800.h"
#include "asmsrc/bac800d.h"

/* This trailer simply means "this program has no long variable names */
static const uint8_t trailer[] = {
    0x00, 0x00, 0x00, 0x00, 0xff, 0xfb, 0xff
};

int writebac800(FILE * out, const uint8_t * data, int len, int origin,
                int entrypoint, bool driver, const uint8_t *chain)
{
    uint8_t *loader, *relocdata;
    int loaderlen, reloclen, relocoffset;
    int padding;

    (void)origin;

    if (!have_relocs) {
        fprintf(stderr, "%s: ABC800 .bac files must be relocatable\n",
                program_name);
        return -1;
    }

    if (driver) {
        loader = bac800d_bin;
        loaderlen = sizeof bac800d_bin;
        relocoffset = 0;
        set16(loader + bac800d_SYM_ENTRY, entrypoint);
    } else {
        loader = bac800_bin;
        loaderlen = sizeof bac800_bin;
        relocoffset = bac800_SYM__end - bac800_SYM_LAST_RELOC;
        set16(loader + bac800_SYM_ENTRY, entrypoint);
    }

    reloclen = pack_relocs(&relocdata, relocoffset, !driver);
    if (reloclen < 0)
        return -1;

    /* These fields are common to both bac800 and bac800d */
    set16(loader + bac800_SYM_PRGSZ,
          loaderlen + reloclen + len + sizeof trailer);

    if (chain[0] == '\r')
      chain = "NUL:\r\r\r\r\r\r\r\r\r\r\r\r";

    memcpy(loader + bac800_SYM_b_chainstr, chain, CHAIN_LEN);

    if (driver) {
        set16(loader + bac800d_SYM_DATA_OFFSET,
              loaderlen + reloclen - bac800d_SYM__start);
        set16(loader + bac800d_SYM_COMSZ, len);
    } else {
	set16(loader + bac800_SYM_NEGDATAPTR,
	      -(loaderlen + reloclen - bac800_SYM__start));
    }

    /* The loader already includes the header and BASIC prefix */
    fwrite(loader, 1, loaderlen, out);
    fwrite(relocdata, 1, reloclen, out);
    fwrite(data, 1, len, out);
    fwrite(trailer, 1, sizeof trailer, out);

    /* Pad to the end of a 253-byte sector */
    padding = 252 - (loaderlen + reloclen + len + sizeof trailer - 1) % 253;
    while (padding--)
        putc(0, out);

    return 0;
}
