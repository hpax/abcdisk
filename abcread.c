/*
 * abcread.c
 *
 * Program to extract the contents from an ABC/UFD-DOS filesystem
 */
#include "abcdisk.h"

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

struct pathinfo {
    const char *outdir;		/* System output directory */
    char *dirpath;		/* System directory path buffer */
    char *abcpath;		/* Pointer into dirpath after outdir */
    size_t dirpath_len;		/* Current length of dirpath */
    size_t dirpath_size;	/* Allocated length of dirpath */
};

/* Copy files as given by tree on stdin */
static int
extract_dir_sector(struct pathinfo *path, struct directory *dir,
		   int sectnr, int sectindex)
{
    struct disk *disk = dir->disk;
    const uint8_t *sector = &disk->image[sectnr << 8];
    int err = 0;
    int i;
    size_t dirpath_len = path->dirpath_len;

#ifdef DEBUG
    printf("directory: %s, sectnr %d (0x%x), sectindex %d (%d)\n",
	   *path->abcpath ? path->abcpath : "/", sectnr, sectnr,
	   sectindex, dir->bitmap[sectindex]);
#endif

    /*
     * 16 directory entries per sector, but get the number
     * from the "bitmap".
     */
    for (i = 0; i < dir->bitmap[sectindex]; i++) {
	int hsect, dsect;
	const uint8_t *header;
	const uint8_t *entry = sector + (i << 4);
	int skip, nsec, cleft, len;
	bool is_ufd;
	struct directory ufd;
	FILE *f = NULL;
	enum sectflags whatami;

	path->dirpath_len = dirpath_len;

	hsect = (entry[0] << 3) + (entry[1] >> 5);
	hsect <<= disk->fmt->cluster_shift;
	if (!hsect || (entry[0] & entry[1]) == 0xff ||
	    entry[4] == 0x00 || entry[4] == 0xff)
	    continue;           /* Empty slot */

	header = disk->image + (hsect << 8);

	/* Length of file in sectors, including header block */
	len = entry[2] + (entry[3] << 8);

	/*
	 * Early version of ABC-DOS didn't fill in the length field; those
	 * versions all had cluster size == 1 so we can just read until the
	 * header block runs out...
	 */
	if (len == 0)
	    len = disk->fmt->sectors;

	/* 128 is a kind of extremely conservative value due to multibyte
	   blowup */
	if (path->dirpath_size - path->dirpath_len < 128) {
	    size_t abcpath_delta = path->abcpath - path->dirpath;
	    path->dirpath_size += 4096;
	    path->dirpath = xrealloc(path->dirpath, path->dirpath_size);
	    path->abcpath = path->dirpath + abcpath_delta;
	}

	path->dirpath_len +=
	    unmangle_filename(path->dirpath + path->dirpath_len, entry + 4);

	if (hsect >= disk->fmt->sectors) {
	    fprintf(stderr,
		    "%s: header sector out of range %d/%d (dir %d:%d)\n",
		    path->abcpath, hsect, disk->fmt->sectors, sectnr, i);
	    err++;
	    continue;
	} else if (disk->meta[hsect].flags &&
		   disk->meta[hsect].flags != SF_SEEN_HDR) {
	    fprintf(stderr, "%s: header sector already visited as %s: %d/%d (dir %d:%d)\n",
		    path->abcpath, seen[disk->meta[hsect].flags],
		    hsect, disk->fmt->sectors, sectnr, i);
	    err++;
	    continue;
	}
	disk->meta[hsect].flags = SF_SEEN_HDR;

	is_ufd = !memcmp(entry + 12, "Ufd", 3);
	if (is_ufd) {
            make_dir(path->dirpath);
	    path->dirpath[path->dirpath_len++] = '/';
	    path->dirpath[path->dirpath_len] = '\0';
	    memset(&ufd, 0, sizeof ufd);
	    ufd.disk = disk;
	    ufd.block = hsect >> disk->fmt->cluster_shift;
	    len = 18;		/* Header+bitmap+16 directory sectors, max */
	} else if (path->outdir) {
            f = fopen(path->dirpath, "wb");
	}

        /* Skip the header block for a file, header block and bitmap for UFD */
	nsec = 0;
        skip = 1;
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

#ifdef DEBUG
		printf("%s: hsect %d (0x%x) dsect %d (0x%x), count %d\n",
		       path->abcpath, hsect, hsect, dsect, dsect, cleft);
#endif

                header += 2;
            }
            cleft--;

            if (skip) {
                skip--;
		continue;
	    }

	    nsec++;

	    whatami = is_ufd ? SF_SEEN_UFD : SF_SEEN_FILE;
	    if (dsect >= disk->fmt->sectors) {
		fprintf(stderr,
			"%s: %s sector out of range %d/%d (dir %d:%d hdr %d)\n",
			path->abcpath, is_ufd ? "ufd" : "file",
			dsect, disk->fmt->sectors, sectnr, i, hsect);
		err++;
		continue;
	    } else if (disk->meta[dsect].flags &&
		       (whatami == SF_SEEN_UFD ||
			disk->meta[dsect].flags != whatami)) {
		fprintf(stderr, "%s: %s sector already visited as %s: %d/%d (dir %d:%d hdr %d)\n",
			path->abcpath, is_ufd ? "ufd" : "file",
			seen[disk->meta[dsect].flags],
			dsect, disk->fmt->sectors, sectnr, i, hsect);
		err++;
		continue;
	    }
	    disk->meta[dsect].flags = whatami;

	    if (is_ufd) {
		if (!ufd.bitmap) {
		    ufd.bitmap = disk->image + (dsect << 8) + 239;
		} else {
		    if (!ufd.dirsec)
			ufd.dirsec = disk->image + (dsect << 8);
		    err += extract_dir_sector(path, &ufd, dsect, nsec-2);
		}
            } else if (f) {
		fwrite(disk->image + (dsect << 8) + 3, 1, 253, f);
            }
	}

	if (f) {
	    if (ferror(f) || fflush(f) || fclose(f)) {
		fprintf(stderr, "%s: %s: %s\n", program, path->dirpath,
			strerror(errno));
		exit(1);
	    }
	}

	if (!path->outdir) {
	    /* Directory listing */
	    printf("%5d %s\n", nsec, path->abcpath);
	}
    }

    path->dirpath[path->dirpath_len = dirpath_len] = '\0';

    return err;
}

static void usage(void)
{
    fprintf(stderr, "abcdisk %s\n", VERSION);
    fprintf(stderr, "Usage: %s format|auto diskimage  [outdir]\n", program);
    show_formats(stderr);
    exit(1);
}

static const struct diskfmt *guess_format(const uint8_t *systrack)
{
    static struct diskfmt fmt;
    int maxclust, nclust;
    int ds, syssecn;
    const uint8_t *syssec, *empty; /* System and empty-system sectors */

    fmt.name = "auto";

    for (syssecn = 6; syssecn <= 14; syssecn += 8) {
	fmt.syssec = syssecn;
	syssec = systrack + (syssecn << 8);
	empty  = syssec + 256;

	fmt.cluster_shift = empty[0xff];
	if (fmt.cluster_shift <= 5)	/* Otherwise > 64K sectors */
	    break;			/* Is it really this simple? */
    }

    if (fmt.cluster_shift > 5) {
	fprintf(stderr, "Invalid cluster shift: %d\n", fmt.cluster_shift);
	return NULL;
    }

    /*
     * Clusters marked unusable in the backup system track at the end
     * can be interpreted as the length of the disk. It MAY be caused
     * by bad sectors, but it doesn't actually matter.
     */
    for (maxclust = 239*8-1; maxclust >= 0; maxclust--) {
	if (!(empty[maxclust >> 3] & (0x80 >> (maxclust & 3))))
	    break;
    }

    nclust = maxclust + 1;

    fmt.sectors = nclust << fmt.cluster_shift;
    if (fmt.sectors < 24) {
	/* Min: 8 for sysinfo, 2x8 for dir */
	fprintf(stderr, "Unable to locate end of disk\n");
	return NULL;
    }

    /* We don't need a geometry to read. */

    /*
     * Try to figure out the location and length of the MFD. 16 refers
     * to the backup directory on ABC-DOS and the only directory on
     * UFD-DOS, so it is always safe for reading.
     */
    fmt.dirsec[0] = fmt.dirsec[1] = 16;
    for (ds = 0; ds < 16; ds++) {
	if (syssec[239+ds] < 1 || syssec[239+ds] > 16)
	    break;
    }

    fmt.dirsecs = ds;

    return &fmt;
}

int main(int argc, char *argv[])
{
    struct disk *disk;
    const struct diskfmt *fmt;
    FILE *f;
    int i;
    const char *format, *infile, *outdir;
    uint8_t systrack[16*256];
    struct pathinfo path;
    size_t outdir_len;

    setlocale(LC_ALL, "");

    program = argv[0];

    if (argc < 3 || argc > 4)
	usage();

    format = argv[1];
    infile = argv[2];
    outdir = argv[3];

    f = !strcmp(infile, "-") ? stdin : fopen(infile, "rb");
    if (!f) {
       perror(infile);
       exit(1);
    }

    if (fread(systrack, 1, sizeof systrack, f) != sizeof systrack) {
	fprintf(stderr, "%s: disk image too short\n", infile);
	exit(1);
    }

    if (!strcmp(format, "auto") || !format[0]) {
	fmt = guess_format(systrack);
	if (!fmt) {
	    fprintf(stderr, "%s: unable to guess disk format (corrupt?)\n", infile);
	    exit(1);
	}
    } else if (!(fmt = get_format(format))) {
	usage();
    }

    disk = allocate_disk(fmt);

    memcpy(disk->image, systrack, sizeof systrack);
    fread(disk->image + sizeof systrack, 1,
	  (fmt->sectors << 8) - sizeof systrack, f);
    if (ferror(f)) {
       perror(infile);
       exit(1);
    }
    if (f != stdin)
        fclose(f);

    /* If the target directory doesn't exist, try to create it */
    if (outdir && mkdir(outdir, 0777) && errno != EEXIST) {
	perror(outdir);
	exit(1);
    }

    memset(&path, 0, sizeof path);
    path.outdir       = outdir;
    path.dirpath_len  = outdir_len = outdir ? strlen(outdir) : 0;
    path.dirpath_size = path.dirpath_len + 8192; /* Kind of arbirary */
    path.dirpath      = xmalloc(path.dirpath_size);
    if (outdir_len) {
	char term = outdir[outdir_len-1];

	memcpy(path.dirpath, outdir, outdir_len);

	if (term != '/'
#if defined(__MSDOS__) || defined(__WIN32__)
	    && term != '\\' && term != ':'
#endif
	    ) {
	    path.dirpath[path.dirpath_len++] = '/';
	}
    }
    path.abcpath = path.dirpath + path.dirpath_len;
    *path.abcpath = '\0';

    /* Process the MFD */
    disk->mfd.disk = disk;
    disk->mfd.bitmap = disk->image + (disk->fmt->syssec << 8) + 239;
    disk->mfd.dirsec = disk->image + (disk->fmt->dirsec[0] << 8);
    disk->mfd.block  = 0;

    for (i = 0; i < disk->fmt->dirsecs; i++) {
	extract_dir_sector(&path, &disk->mfd, disk->fmt->dirsec[0]+i, i);
    }
    free_disk(disk);
    free(path.dirpath);

    return 0;
}
