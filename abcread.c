/*
 * abcread.c
 *
 * Program to extract the contents from an ABC/UFD-DOS filesystem
 */
#include "abcdisk.h"

static size_t pathprefix_len;

enum sectflags {
    SF_NOT_SEEN,
    SF_SEEN_SYS,
    SF_SEEN_MFD,
    SF_SEEN_UFD,
    SF_SEEN_HDR,
    SF_SEEN_FILE,
};

static const char * const seen[] =
{
    "???", "system", "mfd", "ufd", "header", "file"
};

/* Copy files as given by tree on stdin */
static int
extract_dir_sector(struct disk *disk, const char *dirpath, int sectnr)
{
    char filename[PATH_MAX], *p;
    unsigned char *sector;
    unsigned char *header;
    int i, hsect, dsect, len;
    int ufd, skip, cleft;
    FILE *f = NULL;

    /* 16 directory entries per sector */
    sector = disk->image + (sectnr << 8);

    for (i = 0; i < 16; i++, sector += 16) {
        hsect = (sector[0] << 3) + (sector[1] >> 5);
        hsect <<= disk->fmt->cluster_shift;
        if (!hsect || (sector[0] & sector[1]) == 0xff ||
            sector[4] == 0x00 || sector[4] == 0xff)
            continue;           /* Empty slot */

        header = disk->image + (hsect << 8);

        /* Length of file in sectors, including header block */
        len = sector[2] + (sector[3] << 8);

        /*
         * Early version of ABC-DOS didn't fill in the length field; those
         * versions all had cluster size == 1 so we can just read until the
         * header block runs out...
         */
        if (len == 0)
            len = disk->fmt->sectors;

        ufd = !memcmp(sector + 12, "Ufd", 3);
        p = filename + sprintf(filename, "%s/", dirpath);
        unmangle_filename(p, sector + 4);

	if (hsect >= disk->fmt->sectors) {
	    fprintf(stderr,
		    "%s: header sector out of range %d/%d (dir %d:%d)\n",
		    filename + pathprefix_len,
		    hsect, disk->fmt->sectors, sectnr, i);
	    continue;
	} else if (disk->meta[hsect].flags) {
	    fprintf(stderr, "%s: header sector already visited as %s: %d/%d (dir %d:%d)\n",
		    filename + pathprefix_len, seen[disk->meta[hsect].flags],
		    hsect, disk->fmt->sectors, sectnr, i);
	    continue;
	}
	disk->meta[hsect].flags = SF_SEEN_HDR;

	if (ufd)
            make_dir(filename);
        else
            f = fopen(filename, "wb");

        /* Skip the header block for a file, header block and bitmap for UFD */
        skip = 1 + ufd;
        cleft = 0;
        dsect = -1;
        header += 4;

        while (len--) {
            if (cleft) {
                dsect++;
            } else {
                if ((header[0] & header[1]) == 0xff)
                    break;      /* Premature end of data */

                dsect = (header[0] << 3) + (header[1] >> 5);
                dsect <<= disk->fmt->cluster_shift;
                cleft = ((header[1] & 31) + 1) << disk->fmt->cluster_shift;

                header += 2;
            }
            cleft--;

            if (skip) {
                skip--;
		continue;
	    }

	    if (dsect >= disk->fmt->sectors) {
		fprintf(stderr,
			"%s: %s sector out of range %d/%d (dir %d:%d hdr %d)\n",
			filename + pathprefix_len, ufd ? "ufd" : "file",
			dsect, disk->fmt->sectors, sectnr, i, hsect);
		continue;
	    } else if (disk->meta[dsect].flags) {
		fprintf(stderr, "%s: %s sector already visited as %s: %d/%d (dir %d:%d hdr %d)\n",
			filename + pathprefix_len, ufd ? "ufd" : "file",
			seen[disk->meta[dsect].flags],
			dsect, disk->fmt->sectors, sectnr, i, hsect);
		continue;
	    }

	    disk->meta[dsect].flags = ufd ? SF_SEEN_UFD : SF_SEEN_FILE;
	    if (ufd) {
                extract_dir_sector(disk, filename, dsect);
            } else {
                fwrite(disk->image + (dsect << 8) + 3, 1, 253, f);
            }
        }

        if (!ufd)
            fclose(f);
    }

    return 0;
}

int main(int argc, char *argv[])
{
    struct disk *disk;
    const struct diskfmt *fmt;
    FILE *f;
    int i;

    setlocale(LC_ALL, "");

    program = argv[0];

    if (argc != 4 || !(fmt = get_format(argv[1]))) {
	fprintf(stderr, "abcdisk %s\n", VERSION);
        fprintf(stderr, "Usage: %s format file outdir\n", program);
        show_formats(stderr);
        exit(1);
    }

    disk = allocate_disk(fmt);

    f = !strcmp(argv[2], "-") ? stdin : fopen(argv[2], "rb");
    if (!f) {
       perror(argv[2]);
       exit(1);
    }
    fread(disk->image, 1, fmt->sectors << 8, f);
    if (ferror(f)) {
       perror(argv[2]);
       exit(1);
    }
    if (f != stdin)
        fclose(f);

    /* If the target directory doesn't exist, try to create it */
    if (mkdir(argv[3], 0777) && errno != EEXIST) {
	perror(argv[3]);
	exit(1);
    }

    /* The passed-in directory name */
    pathprefix_len = strlen(argv[3]);

    /* Extract files */
    for (i = 0; i < disk->fmt->dirsecs; i++) {
	int mfdsec = disk->fmt->dirsec[0] + i;
	disk->meta[mfdsec].flags = SF_SEEN_MFD;
        extract_dir_sector(disk, argv[3], mfdsec);
    }

    free_disk(disk);

    return 0;
}
