#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include "util.h"

static const struct diskfmt formats[] =
  {
    { "fd2",	     40*1* 8, 0,  6,  8 },
    { "abc830",      40*1*16, 0,  6,  8 },
    { "abc830-ufd",  40*1*16, 0, 14, 16 },
    { "abc832",      80*2*16, 2, 14, 16 },
    { "abc834",      80*2*16, 2, 14, 16 },
    { "abc838",      77*2*26, 2, 14, 16 },
    { "hd",         238*8*32, 5, 14, 16 },
    { "",           238*8*32, 5, 14, 16 },
    { NULL, 0, 0, 0 }
  };

const struct diskfmt *get_format(const char *name)
{
  const struct diskfmt *fmt;

  for (fmt = formats; fmt->name; fmt++) {
    if (!strcmp(fmt->name, name))
      return fmt;
  }

  return NULL;
}
