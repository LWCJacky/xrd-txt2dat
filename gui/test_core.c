#include <stdio.h>
#include "core.h"

int main(int argc, char **argv)
{
    FILE *f;
    long len;
    unsigned char *buf;
    size_t n, i;
    xrd_result r;

    if (argc != 3) return 2;
    f = fopen(argv[1], "rb");
    if (!f) return 2;
    fseek(f, 0, SEEK_END);
    len = ftell(f);
    fseek(f, 0, SEEK_SET);
    buf = malloc((size_t)len + 2);
    n = fread(buf, 1, (size_t)len, f);
    fclose(f);
    n = xrd_normalize(buf, n);
    if (xrd_parse((const char *)buf, n, &r) != 0) return 3;
    printf("%s: points=%zu anode=%s alpha1=%s order=%d uneven=%d neg=%d\n", argv[1], r.n,
           r.anode, r.alpha1, r.bad_order, r.uneven_step, r.negative);
    if (r.n < XRD_MIN_POINTS) return 1;
    f = fopen(argv[2], "wb");
    if (!f) return 2;
    for (i = 0; i < r.n; i++)
        fprintf(f, "%.*s %.*s\n", r.pts[i].alen, r.pts[i].a, r.pts[i].blen, r.pts[i].b);
    fclose(f);
    return 0;
}
