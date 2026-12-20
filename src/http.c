#include "common.h"
#include "http.h"

void decode(char *s)
{
    char *r = s, *w = s;
    while (*r) {
        if (*r == '+') {
            *w++ = ' ';
            r++;
        } else if (*r == '%' && isxdigit((unsigned char)r[1]) && isxdigit((unsigned char)r[2])) {
            char t[3] = {r[1], r[2], 0};
            *w++ = (char)strtol(t, NULL, 16);
            r += 3;
        } else
            *w++ = *r++;
    }
    *w = 0;
}

void field(const char *k, char *out, size_t n)
{
    char pat[80], raw[768];
    snprintf(pat, sizeof pat, "%s=", k);
    char *p = strstr(formbody, pat);
    while (p && p != formbody && p[-1] != '&')
        p = strstr(p + 1, pat);
    if (!p) {
        *out = 0;
        return;
    }
    p += strlen(pat);
    size_t i = 0;
    while (*p && *p != '&' && i + 1 < sizeof raw)
        raw[i++] = *p++;
    raw[i] = 0;
    decode(raw);
    size_t len = strnlen(raw, n - 1);
    memcpy(out, raw, len);
    out[len] = 0;
}

void redirect(const char *location)
{
    printf("Status: 303 See Other\r\nLocation: %s\r\n\r\n", location);
}
