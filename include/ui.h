#ifndef UI_H
#define UI_H

#include "common.h"

void out(const char *s);
void h(const char *s);
void link_(const char *a, const char *t);
void page(const char *title);
void endpage(void);
void table(const char *title, const char *head, const char *sql);

#endif
