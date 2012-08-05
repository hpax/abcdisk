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

struct diskfmt {
  const char *name;
  unsigned int ntracks;		/* Total tracks (max 238) */
  unsigned int track_shift;	/* Size of a track in sectors (max 256) */
  unsigned int cluster_shift;	/* Size of a cluster (typically track/8) */
};

static struct disk disk;

struct directory {
  unsigned char *bitmap;	/* Directory entry "bitmap" area */
  unsigned char *dirsec;	/* Actual directory sector */
  unsigned int block;		/* UFD block pointer (0 for MFD) */
};

/* Global bitmap */
unsigned char *bitmap = image+(14*256);

/* Master file directory */
struct directory mfd = {
  image+(14*256),		/* Directory entry "bitmap" */
  image+(16*256),		/* Directory sectors */
  0
};

struct disk {
  const struct diskfmt *fmt;	/* Format descriptor */
  unsigned char *image;		/* Image of the disk */
  unsigned char *bitmap;	/* Pointer to the bitmap inside the disk */
  struct directory mfd;
  int nextblock;		/* Next unassigned block number */
};

/*
 * Set a bit in the bitmap
 */
static void mark_used(struct disk *disk, unsigned int cluster)
{
  disk->bitmap[cluster >> 3] |= (1U << (cluster & 7));
}

static struct disk *allocate_disk(const struct diskfmt *fmt)
{
  struct disk *disk = xmalloc(sizeof(struct disk));
  size_t size = (fmt->track * fmt->ntracks) << 8;
  int i, starter;

  memset(disk, 0, sizeof *disk);

  disk->fmt = fmt;
  disk->image = xzalloc(size);
  disk->bitmap = disk->image + 14*256;
  disk->mfd.bitmap = disk->image + 14*256;
  disk->mfd.dirsec = disk->image + 16*256;
  disk->nextblock = 32;

  /* Post-formatting content? */
  memset(disk->image, 0xe5, size);

  /* Create empty bitmap */
  memset(disk->bitmap, 0, fmt->tracks);
  memset(disk->bitmap+fmt->tracks, 0xff, 0xe9-fmt->tracks);
  memset(disk->bitmap+0xe9, 0x01, 16);	/* MFD bitmap */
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
}

/*
 * Find a free cluster in the bitmap; return the cluster number
 */
static int get_cluster(struct disk *disk)
{
  int i, j;
  unsigned char b;

  for (i = 0; i < disk->fmt->tracks; i++) {
    if ((b = disk->bitmap[i]) != 0xff) {
      i <<= 3;
      while (b & 1) {
	b >>= 1;
	i++;
      }
      mark_used(disk, i);
      return i;
    }
  }

  fprintf(stderr, "%s: output disk full\n", stderr);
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
 * Copy a file
 */
int copy_file(const char *filename, struct disk *disk, struct directory *dir)
{
  int size;
  int nblocks, nclust, cluster, secperclust;
  char mangled_name[12];
  int dirs, dirp;		/* Directory (sector,position) */
  unsigned char *dirent;
  unsigned char *data, *src;
  int i;
  int blockno, cleft, block, bleft;
  unsigned char *header, *dp;

  data = src = read_file(filename, &size);

  nblocks = (size+252)/253 + 1;
  secperclust = 1 << disk->fmt->cluster_shift;
  nclust = (nblocks+secperclust-1) >> disk->fmt->cluster_shift;

  mangle_name(mangled_name, filename);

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
    free(data);
    return -1;
  }

  dirent = dir->dirsec + dirs*256 + dirp*16;

  memcpy(dirent+4, mangled_name, 11);

  /* Allocate first cluster */
  cluster = get_cluster(disk);

  dirent[0] = cluster >> 3;
  dirent[1] = cluster << 5;
  dirent[2] = nblocks & 0xFF;
  dirent[3] = nblocks >> 8;

  /* Create "file header" */
  dp = header = disk->image + (cluster << (disk->fmt->cluster_shift+8));
  cleft = secperclust - 1;	/* Left in the first cluster */

  memset(header, 0, 256);

  *header++ = (dirp << 4) + dirs;
  *header++ = 0;		/* Header = block 0 */
  *header++ = 0;		/* Header = block 0 */
  *header++ = 0xFF;
  /* Starting extent has one cluster in it */
  header[0] = cluster >> 3;
  header[1] = (cluster << 5) + 0; /* Bits[4:0] = extend size minus one */

  /* Actually copy the file */
  blockno = 0;
  while ( size ) {
    int nbytes = (size > 253) ? 253 : size;

    blockno++;

    if (cleft) {
      dp += 256;		/* Subsequent sector */
      cleft--;
    } else {
      cluster = get_cluster(disk);
      dp = disk->image + (cluster << (disk->fmt->cluster_shift+8));
      cleft = secperclust - 1;
      if (cluster == ((header[0] << 3) + (header[1] >> 5) + 1) &&
	  (header[1] & 31) < 31) {
	header[1]++;
      } else {
	header += 2;
	header[0] = cluster >> 3;
	header[1] = (cluster << 5) + 0;
      }
    }

    dp[0] = (dirp << 4) + dirs;
    dp[1] = blockno & 0xFF;
    dp[2] = blockno >> 8;
    memcpy(dp+3, src, 253);

    size -= nbytes;
    src += 253;
  }

  /* Terminate the header */
  header += 2;
  header[0] = 0xFF;
  header[1] = 0xFF;

  free(data);

  return 0;
}

/*
 * Create a UFD
 */
struct directory *make_ufd(const char *filename, struct directory *dir)
{
  int nblocks, nclust;
  char mangled_name[12];
  int dirs, dirp;		/* Directory (sector,position) */
  unsigned char *dirent;
  struct directory *ufd = malloc(sizeof(struct directory));
  int i;

  nblocks = 18;
  nclust  = (nblocks+31)/32;

  mangle_name(mangled_name, filename);
  memcpy(mangled_name+8, "Ufd", 4);

  /* Find and create directory entry */

  dirp = -1;
  for ( dirs = 0 ; dirs < 16 ; dirs++ ) {
    if ( dir->bitmap[0xEF+dirs] < 0x10 ) {
      dirp = dir->bitmap[0xEF+dirs]++;
      break;
    }
  }

  if ( dirs == 16 ) {
    free(ufd);
    return NULL;
  }

  dirent = dir->dirsec + dirs*256 + dirp*16;

  memcpy(dirent+4, mangled_name, 11);
  dirent[0] = nextblock >> 8;
  dirent[1] = nextblock & 0xE0;
  dirent[2] = nblocks & 0xFF;
  dirent[3] = nblocks >> 8;

  /* Create "file header" */
  {
    int block = nextblock;
    int cleft = nclust;
    unsigned char *header = image + nextblock*256;

    memset(header, 0, 256);

    *header++ = (dirp << 4) + dirs;
    *header++ = 0;
    *header++ = 0;
    *header++ = 0xFF;

    while ( cleft ) {
      int nc = cleft > 32 ? 32 : cleft;
      *header++ = block >> 8;
      *header++ = (block & 0xE0) | (nc-1);
      cleft -= nc;
      block += nc;
    }

    *header++ = 0xFF;
    *header++ = 0xFF;
  }

  /* Create "bitmap" */
  {
    unsigned char *bitmap = image + (nextblock+1)*256;
    int dirs_block = dir->block ? dir->block+2 : 0;

    memset(bitmap, 0, 256);
    bitmap[0] = (dirp << 4) + dirs;
    bitmap[1] = 1;
    bitmap[2] = 0;
    bitmap[3] = dirs_block & 0xFF;
    bitmap[4] = dirs_block >> 8;
    bitmap[5] = (dirp << 4) + dirs;

    ufd->bitmap = bitmap;
  }

  /* Create "data" */
  ufd->dirsec = image + (nextblock+2)*256;
  memset(ufd->dirsec, 0xFF, 16*256);

  /* Pointer to this UFD */
  ufd->block = nextblock;

  /* Mark sectors used */
  for ( i = 0 ; i < nclust*32 ; i++ )
    mark_used(nextblock++);

  return ufd;
}

/* Copy files as given by tree on stdin */
int get_files(const char *dirpath, struct directory *ufd)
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
      subdir = make_ufd(filename, ufd);
      get_files(filename, subdir);
    } else {
      copy_file(filename, ufd);
    }
  }
  closedir(d);

  return 0;
}

int main(int argc, char *argv[])
{
  int i;

  setlocale(LC_ALL, "");

  program = argv[0];

  memset(image, 0xe5, 238*256*256);

  /* Create empty bitmap */
  image[0xF00] = 0x80;
  memset(image+0xF01, 0x00, 237);
  image[0xFEE] = 0xFF;
  memset(image+0xFEF, 0x01, 16);
  image[0xFFF] = 0x00;

  /* Copy empty bitmap to live bitmap */
  memcpy(image+0xE00, image+0xF00, 256);

  /* Create directory sectors */
  for ( i = 16 ; i < 32 ; i++ ) {
    memset(image+(i << 8), 0x00, 16);
    memset(image+(i << 8)+16, 0xFF, 240);
  }

  /* Install files */
  get_files(argv[1], &mfd);

  /*** DO STUFF ***/

  /* Finally, write out image */
  fwrite(image, 1, 238*256*256, stdout);

  return 0;
}

