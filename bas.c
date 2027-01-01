/* Copyright (C) 2026 H. Peter Anvin <hpa@zytor.com> */

#include "compiler.h"
#include "bin2abc.h"

#define MAXLINE 79
#define COMPRESS_RUN 16

int writebas(FILE *out, struct bindata *in)
{
    const uint8_t *data;
    const bool *isset;
    int nextaddr = 0;
    int addr;
    char buf[MAXLINE+1];
    int buf_len = 0;
    int line = in->firstline;

    apply_relocs(in);

    data = in->data;
    isset = in->isset;

    for (addr = 0; addr < MAX_ADDR; addr = nextaddr) {
        if (isset[addr]) {
	    uint8_t c = data[addr];
	    int n = 1;

	    while (addr+n < MAX_ADDR && isset[addr+n] && data[addr+n] == c)
		n++;		/* Multiple consecutive bytes */

            if (buf_len &&
                (n >= COMPRESS_RUN ||
		 buf_len > MAXLINE-5)) {
		buf[buf_len++] = '\n';
		fwrite(buf, 1, buf_len, out);
		buf_len = 0;
	    }

	    if (n >= 16) {
		nextaddr = addr + n;
		fprintf(out,
			"%d FOR Z%%=%d%% TO %d%% : POKE Z%%,%d%% : NEXT Z%%\n",
			line++, addr, nextaddr-1, c);
	    } else {
		if (!buf_len) {
		    buf_len = snprintf(buf, sizeof buf, "%d POKE %d%%",
				       line++, addr);
		}

		buf_len += snprintf(buf + buf_len, sizeof buf - buf_len,
				    ",%d%%", c);
		nextaddr = addr + 1;
	    }
	} else {
	    if (buf_len) {
		buf[buf_len++] = '\n';
		fwrite(buf, 1, buf_len, out);
		buf_len = 0;
	    }
	    nextaddr = addr + 1;
	}
    }

    if (buf_len) {
	buf[buf_len++] = '\n';
	fwrite(buf, 1, buf_len, out);
    }

    if (in->subroutine) {
	fprintf(out, "%d RETURN\n", line++);
    } else {
	if (in->entrypoint >= 0) {
	    if (in->catch) {
		fprintf(out, "%d ON ERROR GOTO %d\n", line, line+1);
		line++;
	    }
	    fprintf(out, "%d Z%%=CALL(%d%%,ERRCODE)\n", line++,
		    in->entrypoint);
	}

	switch (in->chain[0]) {
	case ':':
	    fprintf(out, "%d END\n", line++);
	    break;
	case '\0':
	case ' ':
	    /* Make it work on both ABC80 and 800 */
	    fprintf(out, "%d ON ERROR GOTO %d\n", line, line+2);
	    fprintf(out, "%d CHAIN \"\"\n", line+1); /* ABC80 */
	    fprintf(out, "%d CHAIN \"NUL:\"\n", line+2); /* ABC800 */
	    line += 3;
	    break;
	default:
	    fprintf(out, "%d CHAIN \"%s\"\n", line++, in->chain);
	    break;
	}
    }

    return 0;
}
