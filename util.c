#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include "util.h"

const char *program;

void *xmalloc(size_t len)
{
  void *p = malloc(len);

  if (!p) {
    perror(program);
    exit(1);
  }

  return p;
}

struct disk *allocate_disk(const struct diskfmt *fmt)
{
  struct disk *disk = xmalloc(sizeof(struct disk));
  size_t size = (fmt->ntracks) << (fmt->track_shift + 8);
  int i, starter;

  memset(disk, 0, sizeof *disk);

  disk->fmt = fmt;
  disk->image = xmalloc(size);
  disk->bitmap = disk->image + (fmt->syssec << 8);
  disk->mfd.disk = disk;
  disk->mfd.bitmap = disk->bitmap;
  disk->mfd.dirsec = disk->bitmap + 2*256;
  disk->mfd.block = 0;		/* This is the MFD */

  /* Post-formatting content? */
  memset(disk->image, 0x40, size);

  /* Create empty bitmap */
  memset(disk->bitmap, 0, fmt->ntracks);
  memset(disk->bitmap+fmt->ntracks, 0xff, 239-fmt->ntracks);
  memset(disk->bitmap+239, 0x01, 16);	/* MFD bitmap */
  disk->bitmap[0xff] = 0x00;

  /* Mark the first 32 sectors used */
  starter = 32 >> fmt->cluster_shift;
  for (i = 0; i < starter; i++)
    mark_used(disk, i);

  /* Copy bitmap to backup empty bitmap (= bad block map) */
  memcpy(disk->bitmap + 256, disk->bitmap, 256);

  /* Create MFD directory sectors */
  for ( i = 16 ; i < 32 ; i++ ) {
    memset(disk->image+(i << 8), 0x00, 16);
    memset(disk->image+(i << 8)+16, 0xFF, 240);
  }

  return disk;
}
