#include <stdio.h>
#include <string.h>
#define WR(f, s) fputs(s, f)
/* C99 7.19.3p8: several files open at once, each with its own position (FOPEN_MAX is at least 8) */
int main(void) {
    FILE *f[12];
    char buf[8];
    int i;
    size_t n;
    for (i = 0; i < 12; i++) {
        char name[16];
        sprintf(name, "io_m%d.txt", i);
        f[i] = fopen(name, "w");
        if (!f[i]) { printf("open %d failed\n", i); return 0; }
        WR(f[i], "x");
    }
    for (i = 0; i < 12; i++) fclose(f[i]);
    for (i = 0; i < 12; i++) {
        char name[16];
        sprintf(name, "io_m%d.txt", i);
        f[i] = fopen(name, "r");
        if (!f[i]) { printf("reopen %d failed\n", i); return 0; }
    }
    for (i = 0; i < 12; i++) {
        n = fread(buf, 1, sizeof buf, f[i]);
        printf("%d:%u ", i, (unsigned)n);
        fclose(f[i]);
        {
            char name[16];
            sprintf(name, "io_m%d.txt", i);
            remove(name);
        }
    }
    printf("\n");
    return 0;
}
