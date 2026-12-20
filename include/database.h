#ifndef DATABASE_H
#define DATABASE_H

#include "common.h"

void sqlq(const char *in, char *out, size_t n);
int query(const char *s);

#endif
