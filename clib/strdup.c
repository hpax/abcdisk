#include "compiler.h"

#ifndef HAVE_STRDUP

char *strdup(const char *s)
{
    size_t len = strlen(s);
    char *p = malloc(len+1);
    if (!p)
	return NULL;

    return memcpy(p, s, len+1);
}

#endif
