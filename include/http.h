#ifndef HTTP_H
#define HTTP_H

#include "common.h"

void decode(char *s);
void field(const char *k, char *out, size_t n);
void redirect(const char *location);

#endif
