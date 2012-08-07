#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include "util.h"

static const struct diskfmt formats[] =
  {
    { "fd2",	     40, 3, 0,  6 },
    { "abc830",      80, 3, 0,  6 },
    { "abc830-ufd",  80, 3, 0, 14 },
    { "abc832",      80, 5, 2, 14 },
    { "abc834",      80, 5, 2, 14 },
    { "hd",         238, 8, 5, 14 },
    { "",           238, 8, 5, 14 },
    { NULL, 0, 0, 0, 0 }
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
