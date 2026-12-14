#include <stdio.h>
#define WR(f, s) fputs(s, f)
/* C99 7.19.5.3: a stream opened "w" can be repositioned and written: the rest of the file stays */
int main(void) {
    FILE *f = fopen("io_wf.txt", "w");
    char buf[16];
    size_t n;
    if (!f) { printf("cannot write\n"); return 0; }
    WR(f, "abcdef");
    fseek(f, 2, SEEK_SET);
    WR(f, "X");
    fclose(f);
    f = fopen("io_wf.txt", "r");
    n = fread(buf, 1, sizeof buf, f);
    printf("%u: %.*s\n", (unsigned)n, (int)n, buf);
    fclose(f);
    remove("io_wf.txt");
    return 0;
}
