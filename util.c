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

