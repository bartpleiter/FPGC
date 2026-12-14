#include <stdio.h>
#define WR(f, s) fputs(s, f)
/* C99 7.19.5.3: "r+" opens an existing file for update: a write at the start replaces the first byte */
int main(void) {
    FILE *f = fopen("io_rp.txt", "w");
    char buf[16];
    size_t n, w;
    if (!f) { printf("cannot write\n"); return 0; }
    WR(f, "hello");
    fclose(f);
    f = fopen("io_rp.txt", "r+");
    if (!f) { printf("cannot open r+\n"); return 0; }
    w = fwrite("J", 1, 1, f);
    printf("fwrite returned %u\n", (unsigned)w);
    fclose(f);
    f = fopen("io_rp.txt", "r");
    n = fread(buf, 1, sizeof buf, f);
    printf("%u: %.*s\n", (unsigned)n, (int)n, buf);
    fclose(f);
    remove("io_rp.txt");
    return 0;
}
