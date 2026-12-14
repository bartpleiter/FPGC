#include <stdio.h>
#include <stdlib.h>
#include <string.h>
/* C99 7.19.10.3, 7.19.5.3: a stream fopen just opened has its error indicator clear, and
 * reading it to the end sets end of file, not error. The heap is first filled with
 * freed blocks of 0xff bytes (every other one, so they stay apart), so a FILE whose fields are not all set reads garbage. */
static void *keep[256];
static int nkeep;
static void dirty(void) {
    void *p[128];
    int i;
    for (i = 0; i < 128; i++) {
        p[i] = malloc(16 + 4 * (i % 32));
        if (p[i]) memset(p[i], 0xff, 16 + 4 * (i % 32));
    }
    for (i = 0; i < 128; i++) {
        if (i % 2 == 0) free(p[i]); /* every other block, so freed ones do not merge */
        else if (nkeep < 256) keep[nkeep++] = p[i];
    }
}
int main(void) {
    FILE *f = fopen("fe_fresh.txt", "w");
    int c, n = 0, k;
    char buf[8];
    if (!f) { printf("cannot write\n"); return 0; }
    fputs("hello\n", f);
    fclose(f);
    for (k = 0; k < 3; k++) {
        dirty();
        f = fopen("fe_fresh.txt", k == 2 ? "rb" : "r");
        if (!f) { printf("cannot read\n"); break; }
        printf("open %d: ferror %d feof %d\n", k, ferror(f) != 0, feof(f) != 0);
        if (k == 1) {
            n = (int)fread(buf, 1, sizeof buf, f);
        } else {
            n = 0;
            while ((c = getc(f)) != EOF) n++;
        }
        printf("read %d: ferror %d feof %d\n", n, ferror(f) != 0, feof(f) != 0);
        fclose(f);
    }
    remove("fe_fresh.txt");
    while (nkeep > 0) free(keep[--nkeep]);
    return 0;
}
