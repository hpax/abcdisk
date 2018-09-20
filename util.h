#ifndef UTIL_H
#define UTIL_H

#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <locale.h>
#include <wchar.h>
#include <sys/stat.h>

#if defined(__WIN32__) && !defined(__cygwin__)
# define IS_WINDOWS 1
#endif

#if IS_WINDOWS
# include <direct.h>
# include <io.h>
# include "windir.h"
# define mkdir(x,y) _mkdir(x)
#else
# include <dirent.h>
# include <unistd.h>
#endif

struct diskfmt {
  const char *name;
  unsigned char c, h, s;
  int sectors;			/* Total sectors (max 1911 clusters) */
  unsigned int cluster_shift;	/* Size of a cluster, log2 */
  int syssec;			/* First system sector (bitmap) */
  int dirsec[2];		/* First directory sector (main, backup) */
  int dirsecs;			/* Number of directory sectors */
};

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

const struct diskfmt *get_format(const char *);
void show_formats(FILE *);
struct disk *allocate_disk(const struct diskfmt *fmt);

extern const char *program;
void *xmalloc(size_t);

static inline void mark_used(struct disk *disk, unsigned int cluster)
{
  disk->bitmap[cluster >> 3] |= (0x80 >> (cluster & 7));
}

static inline int is_used(struct disk *disk, unsigned int cluster)
{
  return !!(disk->bitmap[cluster >> 3] & (0x80 >> (cluster & 7)));
}


#endif /* UTIL_H */
