/*
 * abcwrite.c
 *
 * Program to build a populated ABC-DOS hard disk image
 */
#include <ctype.h>
#include <dirent.h>
#include <limits.h>
#include <locale.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <wchar.h>
#include <sys/stat.h>
#include <sys/types.h>
#include "util.h"

struct disk;

struct directory {
  struct disk *disk;		/* This directory belongs to... */
  unsigned char *bitmap;	/* Directory entry "bitmap" area */
  unsigned char *dirsec;	/* Actual directory sector */
  unsigned int block;		/* UFD block pointer (0 for MFD) */
};

struct disk {
  const struct diskfmt *fmt;	/* Format descriptor */
  unsigned char *image;		/* Image of the disk */
  unsigned char *bitmap;	/* Pointer to the bitmap inside the disk */
  struct directory mfd;		/* MFD directory descriptor */
};

/*
 * Set a bit in the bitmap
 */
static void mark_used(struct disk *disk, unsigned int cluster)
{
  disk->bitmap[cluster >> 3] |= (0x80 >> (cluster & 7));
}

static int is_used(struct disk *disk, unsigned int cluster)
{
  return !!(disk->bitmap[cluster >> 3] & (0x80 >> (cluster & 7)));
}

static struct disk *allocate_disk(const struct diskfmt *fmt)
{
  struct disk *disk = xmalloc(sizeof(struct disk));
  size_t size = (fmt->ntracks) << (fmt->track_shift + 8);
  int i, starter;

  memset(disk, 0, sizeof *disk);

  disk->fmt = fmt;
  disk->image = xmalloc(size);
  disk->bitmap = disk->image + 14*256;
  disk->mfd.disk = disk;
  disk->mfd.bitmap = disk->image + 14*256;
  disk->mfd.dirsec = disk->image + 16*256;
  disk->mfd.block = 0;		/* This is the MFD */

  /* Post-formatting content? */
  memset(disk->image, 0xe5, size);

  /* Create empty bitmap */
  memset(disk->bitmap, 0, fmt->ntracks);
  memset(disk->bitmap+fmt->ntracks, 0xff, 239-fmt->ntracks);
  memset(disk->bitmap+239, 0x01, 16);	/* MFD bitmap */
  disk->bitmap[0xff] = 0x00;

  /* Mark the first 32 sectors used */
  starter = 32 >> fmt->cluster_shift;
  for (i = 0; i < starter; i++)
    mark_used(disk, i);

  /* Copy bitmap to backup empty bitmap */
  memcpy(disk->bitmap + 256, disk->bitmap, 256);

  /* Create MFD directory sectors */
  for ( i = 16 ; i < 32 ; i++ ) {
    memset(disk->image+(i << 8), 0x00, 16);
    memset(disk->image+(i << 8)+16, 0xFF, 240);
  }

  return disk;
}

/*
 * Find a free cluster in the bitmap; return the cluster number
 */
static int get_cluster(struct disk *disk, unsigned int cluster_hint)
{
  int nclust, i, x, nc, best, bnc;

  best = -1;
  bnc = 0;

  nclust = disk->fmt->ntracks
    << (disk->fmt->track_shift - disk->fmt->cluster_shift);

  for (i = 0; i < nclust; i++) {
    if (!is_used(disk, i)) {
      /* How long is this? */
      for (x = i, nc = 0; i < nclust && nc < cluster_hint; i++) {
	if (is_used(disk, i))
	  break;
	nc++;
      }
      if (nc == cluster_hint) {
	/* Found as big as we wanted */
	mark_used(disk, x);
	return x;
      } else if (nc > bnc) {
	best = x;
	bnc = nc;
      }
    }
  }

  if (bnc) {
    /* We found *something* at least... */
    mark_used(disk, best);
    return best;
  }

  fprintf(stderr, "%s: output disk full\n", program);
  exit(1);
}

/*
 * Returns 0 for OK, -1 for failure
 */
int mangle_name(char *dst, const char *src)
{
  static const wchar_t srcset[] =
    L"0123456789_."
    L"ÉABCDEFGHIJKLMNOPQRSTUVWXYZÄÖÅÜÆØ"
    L"éabcdefghijklmnopqrstuvwxyzäöåüæø";
  static const char dstset[] =
    "0123456789_."
    "@ABCDEFGHIJKLMNOPQRSTUVWXYZ[\\]^[\\"
    "@ABCDEFGHIJKLMNOPQRSTUVWXYZ[\\]^[\\";
  char *d = dst;
  const char *s, *p;
  wchar_t sc;
  const wchar_t *scp;
  char dc;
  int n;

  if ( (p = strrchr(src,'/')) )
    s = p+1;
  else
    s = src;

  memset(dst, ' ', 11);
  dst[11] = '\0';

  mbtowc(NULL, NULL, 0);	/* Reset the shift state */

  while (d < dst+11 && (n = mbtowc(&sc, s, (size_t)~0)) > 0) {
    s += n;

    if ( (scp = wcschr(srcset, sc)) ) {
      dc = dstset[scp - srcset];
    } else {
      dc = '_';
    }

    if ( dc == '.' )
      d = dst+8;
    else
      *d++ = dc;
  }

  return 0;
}

/*
 * Get the contents of a file, and guess whether or not it's a text file
 */

unsigned char *read_file(const char *filename, int *sizep)
{
  FILE *f = fopen(filename, "rb");
  unsigned char buffer[256];
  int i, n;
  int size = 0;
  int binary = 0;
  unsigned char *data, *dp;
  int blocks;

  if ( !f )
    return NULL;

  while ( (n = fread(buffer, 1, sizeof buffer, f)) ) {
    if ( !binary )
      for ( i = 0 ; i < n ; i++ ) {
	if ( (buffer[i] & 0x80) || buffer[i] == 0x00 || buffer[i] == 0x03 ) {
	  binary = 1;
	  break;
	}
      }

    size += n;
  }

  rewind(f);

  if ( binary ) {
    blocks = (size+252)/253;
    data = xmalloc(blocks*253);
    fread(data,size,1,f);
    memset(data+size,0,blocks*253-size);
    size = blocks*253;
  } else {
    int blocks = (size+251)/252 + 1;
    data = xmalloc(blocks*253);

    dp = data;
    while ( memset(buffer, 0, 253),
	    (n = fread(buffer, 1, 252, f)) ) {
      for ( i = 0 ; i < n ; i++ ) {
	if ( buffer[i] == '\n' )
	  buffer[i] = '\r';
      }
      buffer[n] = '\x03';

      memcpy(dp, buffer, 253);
      dp += 253;
    }

    /* Ending block */
    memset(buffer, 0, 6);
    buffer[6] = '\x03';
    memcpy(dp, buffer, 253);
    dp += 253;

    size = dp - data;
  }

  fclose(f);

  *sizep = size;

  return data;
}

/*
 * Create a file object and return a pointer to the header block.
 */
static unsigned char *
create_file(struct directory *dir, const char *mangled_name,
	    unsigned char *data, int size, int ufd)
{
  struct disk *disk = dir->disk;
  int nblocks, cluster, secperclust, clusters;
  int dirs, dirp;		/* Directory (sector,position) */
  unsigned char *dirent;
  int blockno, cleft;
  unsigned char *header, *hdata, *dp;

  nblocks = (size+252)/253 + 1;
  secperclust = 1 << disk->fmt->cluster_shift;
  clusters = (nblocks + secperclust - 1) >> disk->fmt->cluster_shift;

  /* Find and create directory entry */
  dirp = -1;
  for ( dirs = 0 ; dirs < 16 ; dirs++ ) {
    if ( dir->bitmap[0xEF+dirs] < 0x10 ) {
      dirp = dir->bitmap[0xEF+dirs]++;
      break;
    }
  }

  if ( dirs == 16 ) {
    /* Directory full */
    fprintf(stderr, "%s: directory full\n", program);
    return NULL;
  }

  dirent = dir->dirsec + dirs*256 + dirp*16;

  memcpy(dirent+4, mangled_name, 11);

  /* Allocate first cluster */
  cluster = get_cluster(disk, clusters--);
  if (cluster < 0) {
    fprintf(stderr, "get_cluster = %d\n", cluster);
    return NULL;
  }

  dirent[0] = cluster >> 3;
  dirent[1] = cluster << 5;
  dirent[2] = nblocks & 0xFF;
  dirent[3] = nblocks >> 8;

  /* Create "file header" */
  dp = header = disk->image + (cluster << (disk->fmt->cluster_shift+8));
  cleft = secperclust - 1;	/* Left in the first cluster */

  memset(hdata = header, 0, 256);

  *hdata++ = (dirp << 4) + dirs;
  *hdata++ = 0;		/* Header = block 0 */
  *hdata++ = 0;		/* Header = block 0 */
  *hdata++ = 0xFF;
  /* Starting extent has one cluster in it */
  hdata[0] = cluster >> 3;
  hdata[1] = (cluster << 5) + 0; /* Bits[4:0] = extend size minus one */

  /* Actually copy the file */
  blockno = 0;
  while ( size ) {
    int nbytes = (size > 253) ? 253 : size;

    blockno++;

    if (cleft) {
      dp += 256;		/* Subsequent sector */
      cleft--;
    } else {
      cluster = get_cluster(disk, clusters--);
      if (cluster < 0) {
	fprintf(stderr, "get_cluster = %d\n", cluster);
	return NULL;
      }
      dp = disk->image + (cluster << (disk->fmt->cluster_shift+8));
      cleft = secperclust - 1;
      if (cluster == ((hdata[0] << 3) + (hdata[1] >> 5) + 1) &&
	  (hdata[1] & 31) < 31) {
	hdata[1]++;
      } else {
	hdata += 2;
	hdata[0] = cluster >> 3;
	hdata[1] = (cluster << 5) + 0;
      }
    }

    if (ufd && blockno > 1) {
      memset(dp, 0xff, 256);
    } else {
      dp[0] = (dirp << 4) + dirs;
      dp[1] = blockno & 0xFF;
      dp[2] = blockno >> 8;
      memcpy(dp+3, data, 253);
      data += 253;
    }

    size -= nbytes;
  }

  /* Terminate the hdata */
  hdata += 2;
  hdata[0] = 0xFF;
  hdata[1] = 0xFF;

  return header;
}

/*
 * Copy a file
 */
int copy_file(struct directory *dir, const char *filename)
{
  int size;
  char mangled_name[12];
  unsigned char *data;
  unsigned char *header;

  data = read_file(filename, &size);

  mangle_name(mangled_name, filename);

  header = create_file(dir, mangled_name, data, size, 0);
  free(data);
  return header ? 0 : -1;
}

/*
 * Create a UFD
 */
struct directory *make_ufd(struct directory *dir, const char *filename)
{
  char mangled_name[12];
  unsigned char bitmap[253];
  unsigned char *header;
  struct directory *ufd;
  int dirs_block = dir->block ? dir->block+2 : 0;

  ufd = xmalloc(sizeof(struct directory));
  memset(ufd, 0, sizeof *ufd);
  ufd->disk = dir->disk;

  mangle_name(mangled_name, filename);
  memcpy(mangled_name+8, "Ufd", 4);

  memset(bitmap, 0, sizeof bitmap);
  bitmap[0] = dirs_block & 0xFF;
  bitmap[1] = dirs_block >> 8;

  header = create_file(dir, mangled_name, bitmap, 17*253, 1);
  if (!header) {
    fprintf(stderr, "%s: header returns NULL\n", program);
    return NULL;
  }

  if ((header[6] & header[7]) != 0xff) {
    fprintf(stderr, "%s: discontiguous UFD (disk too fragmented)\n", program);
    return NULL;
  }
  
  ufd->bitmap = header + 256;
  ufd->dirsec = header + 512;
  ufd->block = (header - dir->disk->image) >> 8;

  /* The UFD bitmap contains two copies of the self-pointer... */
  ufd->bitmap[5] = ufd->bitmap[0];

  return ufd;
}

/* Copy files as given by tree on stdin */
int get_files(struct directory *ufd, const char *dirpath)
{
  struct stat st;
  DIR *d;
  struct dirent *de;
  char filename[4096];
  struct directory *subdir;

  if ( !(d = opendir(dirpath)) ) {
    perror(dirpath);
    return -1;
  }

  while ( (de = readdir(d)) ) {
    if ( !strcmp(de->d_name, ".") || !strcmp(de->d_name, "..") )
      continue;

    sprintf(filename, "%s/%s", dirpath, de->d_name);
    if ( stat(filename, &st) ) {
      perror(filename);
      continue;
    }
    if ( S_ISDIR(st.st_mode) ) {
      subdir = make_ufd(ufd, filename);
      if (subdir)
	get_files(subdir, filename);
      else
	fprintf(stderr, "%s: make_ufd(%s) failed\n", program, filename);
    } else {
      copy_file(ufd, filename);
    }
  }
  closedir(d);

  return 0;
}

int main(int argc, char *argv[])
{
  struct disk *disk;
  const struct diskfmt *fmt;
  const char *fmt_name;
  char * const *argp;

  setlocale(LC_ALL, "");

  program = argv[0];

  if (argc > 1 && argv[1][0] == '-') {
    fmt_name = argv[1]+1;
    argp = argv + 2;
  } else {
    fmt_name = "";
    argp = argv + 1;
  }

  fmt = get_format(fmt_name);
  if (!fmt) {
    fprintf(stderr, "%s: unknown format: %s\n", program, fmt_name);
    exit(1);
  }

  disk = allocate_disk(fmt);

  /* Install files */
  get_files(&disk->mfd, *argp);

  /* Finally, write out image */
  fwrite(disk->image, 1, fmt->ntracks << (fmt->track_shift + 8), stdout);

  return 0;
}

