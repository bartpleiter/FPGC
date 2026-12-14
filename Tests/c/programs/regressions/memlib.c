/* libc's memory functions (memcpy, memmove, memset, fread): every alignment
   of source and destination, lengths 0 to 72, memmove both overlap directions,
   and fread's return value (C99 7.19.8.1: the number of whole items). */
#include <string.h>
#include <stdio.h>

static unsigned char ref[160], got[160];
static int bad, cur_d;

static void fail(const char *what, int a, int b, int n)
{
    if (!bad)
        printf("FAIL %s\n", what);
    printf("  gap %d src+%d dst+%d len %d\n", cur_d, a, b, n);
    bad = 1;
}

static void fill(unsigned char *p, int off, int n, int seed)
{
    int i;
    for (i = 0; i < n; i++)
        p[off + i] = (unsigned char)(seed * 31 + i * 7);
}

static void one(int a, int b, int n, const char *what)
{
    int i;
    fill(ref, a, n, a + b + n + 1);
    memset(got, 0xA5, sizeof got);
    memcpy(got + b, ref + a, n);
    if (memcmp(got + b, ref + a, n) != 0)
        fail(what, a, b, n);
    /* guards: nothing outside [b, b+n) may change (a word loop that
       overshoots the end or skips the first word must not pass) */
    for (i = 0; i < b + n + 4; i++) {
        int want = (i >= b && i < b + n) ? ref[i - b + a] : 0xA5;
        if (got[i] != (unsigned char)want)
            fail(what, a, b, n);
    }
    memset(got, 0x00, sizeof got);
    memset(got + b, (b & 1) ? -1 : 0x5E, n);
    for (i = 0; i < b + n + 4; i++) {
        int want = (i >= b && i < b + n) ? ((b & 1) ? 0xFF : 0x5E) : 0x00;
        if (got[i] != (unsigned char)want)
            fail("memset", a, b, n);
    }
}

int main(int argc, char **argv)
{
    int a, b, n, d, i, k;
    unsigned char *s;
    (void)argv;
    /* First output: locks this libc's UART pairing while there is still no
       disk, so the fake disk built below cannot turn output into paired
       (stream-marked) mode. */
    printf("begin\n");
    /* memcpy and memset: every alignment pair, lengths 0..140
       (past 140 so the 8-word unrolled paths and both word tails run) */
    for (a = 0; a < 4; a++)
        for (b = 0; b < 4; b++)
            for (n = 0; n <= 140; n++)
                one(a, b, n, "memcpy");

    /* memmove, both overlap directions: gap -8 (src 8 before dst) to +8,
       with dst > src (backward) and dst < src (forward) */
    for (d = -8; d <= 8; d++) {
        if (d == 0)
            continue;
        cur_d = d;
        for (a = 0; a < 4; a++)
            for (b = 0; b < 4; b++)
                for (n = 0; n <= 40; n++) {
                    /* an overlapping memmove in one buffer: ref keeps the
                       bytes before the move, so the expected result is the
                       shift of the source window over the rest */
                    int so, doff, shift;
                    for (i = 0; i < (int)sizeof got; i++)
                        got[i] = ref[i] = (unsigned char)(i * 3);
                    s = got + 20 + a;
                    if (d < 0) { /* dst before src */
                        doff = 20 + a + b;
                        so = doff - d;
                    } else { /* dst after src */
                        so = 20 + a + b;
                        doff = so + d;
                    }
                    shift = doff - so;
                    memmove(s + (d < 0 ? b : b + d), s + b, n);
                    for (i = 0; i < (int)sizeof got; i++) {
                        unsigned char want = ref[i];
                        if (i >= doff && i < doff + n)
                            want = ref[i - shift];
                        if (got[i] != want) {
                            fail("memmove", a, b, n);
                            break;
                        }
                    }
                }
    }

    /* fread: the number of whole items (C99 7.19.8.1). b32cc runs here
       without a disk (argc 0, the boot ROM zeroes its magic), so it builds
       one in SDRAM at 0x03000000 and reads "df" from it; native gcc gets
       argc 1 and uses a real file instead. */
    {
        FILE *f;
        int j;
        if (argc == 0) {
            volatile unsigned *disk = (volatile unsigned *)0x03000000u;
            unsigned char *p;
            unsigned long v = 1;
            disk[0] = 0x4B534944u; /* magic */
            disk[1] = 0;           /* argc */
            p = (unsigned char *)(disk + 2);
            memcpy(p, &v, 4); p += 4;          /* one file */
            v = 2; memcpy(p, &v, 4); p += 4;   /* name length 2 */
            p[0] = 'd'; p[1] = 'f'; p[2] = 0; p += 4;
            v = 13; memcpy(p, &v, 4); p += 4;  /* data size */
            for (k = 0; k < 13; k++)
                p[k] = (unsigned char)('a' + k);
            f = fopen("df", "r");
        } else {
            f = fopen("rdtest", "w");
            if (f) {
                for (k = 0; k < 13; k++)
                    fputc('a' + k, f);
                fclose(f);
            }
            f = fopen("rdtest", "r");
        }
        k = f ? (int)fread(got, 3, 4, f) : -1; /* 12 of 13 bytes: 4 items */
        printf("fread %d\n", k);
        if (f) {
            j = (int)fread(got, 1, 1, f);      /* the 13th byte */
            printf("more %d %c\n", j, got[0]);
            j = (int)fread(got, 1, 1, f);      /* at end of file */
            printf("eof %d\n", j);
            fclose(f);
        } else {
            printf("fopen BAD\n");
            bad = 1;
        }
        if (argc != 0)
            remove("rdtest");
    }

    printf(bad ? "bad\n" : "done\n");
    return bad;
}