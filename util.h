#ifndef UTIL_H
#define UTIL_H

#include <stdlib.h>

struct diskfmt {
  const char *name;
  int ntracks;			/* Total tracks (max 238) */
  unsigned int track_shift;	/* Size of a track in sectors (max 256) */
  unsigned int cluster_shift;	/* Size of a cluster (typically track/8) */
  int syssec;			/* First system sector (bitmap) */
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
