#include "common.h"
#include "database.h"

void sqlq(const char *in, char *out, size_t n)
{
    (void)n;
    mysql_real_escape_string(db, out, in, strlen(in));
}

int query(const char *s)
{
    return mysql_query(db, s) == 0;
}
