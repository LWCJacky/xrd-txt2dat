#ifndef XRD_CORE_H
#define XRD_CORE_H

#include <ctype.h>
#include <stdlib.h>
#include <string.h>

#define XRD_MIN_POINTS 10

typedef struct {
    const char *a, *b;
    int alen, blen;
} xrd_point;

typedef struct {
    xrd_point *pts;
    size_t n, cap;
    char anode[32], alpha1[32];
    int bad_order, uneven_step, negative;
    double step_min, step_max;
} xrd_result;

static size_t xrd_normalize(unsigned char *buf, size_t len)
{
    if (len >= 2 && buf[0] == 0xFF && buf[1] == 0xFE) {
        size_t i, j = 0;
        for (i = 2; i + 1 < len; i += 2)
            buf[j++] = buf[i + 1] ? '?' : buf[i];
        return j;
    }
    if (len >= 3 && buf[0] == 0xEF && buf[1] == 0xBB && buf[2] == 0xBF) {
        memmove(buf, buf + 3, len - 3);
        return len - 3;
    }
    return len;
}

static int xrd_is_delim(char c)
{
    return c == ',' || c == ';' || c == ' ' || c == '\t' || c == '\r' ||
           c == '\f' || c == '\v';
}

static int xrd_num(const char *s, int n, double *out)
{
    char t[64], *e;
    if (n <= 0 || n >= (int)sizeof t) return 0;
    if (!(isdigit((unsigned char)s[0]) || s[0] == '+' || s[0] == '-' || s[0] == '.'))
        return 0;
    memcpy(t, s, (size_t)n);
    t[n] = 0;
    *out = strtod(t, &e);
    return e == t + n;
}

static void xrd_trim(const char **s, const char **e)
{
    while (*s < *e && isspace((unsigned char)**s)) (*s)++;
    while (*e > *s && isspace((unsigned char)(*e)[-1])) (*e)--;
}

static void xrd_meta(const char *s, const char *e, const char *key, char *dst, size_t cap)
{
    size_t k = strlen(key), n;
    if (dst[0] || (size_t)(e - s) <= k || memcmp(s, key, k) != 0) return;
    s += k;
    while (s < e && isspace((unsigned char)*s)) s++;
    if (s >= e || *s != '=') return;
    s++;
    xrd_trim(&s, &e);
    n = (size_t)(e - s);
    if (n == 0) return;
    if (n >= cap) n = cap - 1;
    memcpy(dst, s, n);
    dst[n] = 0;
}

static int xrd_parse(const char *buf, size_t len, xrd_result *r)
{
    const char *end = buf + len, *p, *start = buf;
    double prev = 0;

    memset(r, 0, sizeof *r);

    for (p = buf; p < end;) {
        const char *nl = (const char *)memchr(p, '\n', (size_t)(end - p));
        const char *le = nl ? nl : end, *s = p, *e = le;
        xrd_trim(&s, &e);
        if (e - s == 6 && s[0] == '[' && s[5] == ']' &&
            tolower((unsigned char)s[1]) == 'd' && tolower((unsigned char)s[2]) == 'a' &&
            tolower((unsigned char)s[3]) == 't' && tolower((unsigned char)s[4]) == 'a')
            start = nl ? nl + 1 : end;
        xrd_meta(s, e, "Anode", r->anode, sizeof r->anode);
        xrd_meta(s, e, "Alpha1", r->alpha1, sizeof r->alpha1);
        p = nl ? nl + 1 : end;
    }

    for (p = start; p < end;) {
        const char *nl = (const char *)memchr(p, '\n', (size_t)(end - p));
        const char *le = nl ? nl : end, *q = p;
        const char *tok[2];
        int tl[2], nt = 0;
        double x, y;

        while (q < le && nt < 2) {
            while (q < le && xrd_is_delim(*q)) q++;
            if (q >= le) break;
            tok[nt] = q;
            while (q < le && !xrd_is_delim(*q)) q++;
            tl[nt] = (int)(q - tok[nt]);
            nt++;
        }
        if (nt == 2 && xrd_num(tok[0], tl[0], &x) && xrd_num(tok[1], tl[1], &y)) {
            if (r->n == r->cap) {
                size_t nc = r->cap ? r->cap * 2 : 4096;
                xrd_point *np = (xrd_point *)realloc(r->pts, nc * sizeof *np);
                if (!np) { free(r->pts); r->pts = NULL; return -1; }
                r->pts = np;
                r->cap = nc;
            }
            r->pts[r->n].a = tok[0]; r->pts[r->n].alen = tl[0];
            r->pts[r->n].b = tok[1]; r->pts[r->n].blen = tl[1];
            if (r->n > 0) {
                double st = x - prev;
                if (st <= 0) r->bad_order = 1;
                if (r->n == 1 || st < r->step_min) r->step_min = st;
                if (r->n == 1 || st > r->step_max) r->step_max = st;
            }
            if (y < 0) r->negative = 1;
            prev = x;
            r->n++;
        }
        p = nl ? nl + 1 : end;
    }
    if (!r->bad_order && r->n > 2 && r->step_max > 1.5 * r->step_min)
        r->uneven_step = 1;
    return 0;
}

#endif
