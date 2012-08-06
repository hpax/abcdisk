#ifndef UTIL_H
#define UTIL_H

#include <stdlib.h>

struct diskfmt {
  const char *name;
  int ntracks;			/* Total tracks (max 238) */
  unsigned int track_shift;	/* Size of a track in sectors (max 256) */
  unsigned int cluster_shift;	/* Size of a cluster (typically track/8) */
};

const struct diskfmt *get_format(const char *);
extern const char *program;
void *xmalloc(size_t);

#endif /* UTIL_H */
