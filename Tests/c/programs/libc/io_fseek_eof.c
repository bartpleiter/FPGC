#include <stdio.h>
#define WR(f, s) fputs(s, f)
/* C99 7.19.9.3: a successful fseek clears the end-of-file indicator */
int main(void) {
    FILE *f = fopen("io_fe.txt", "w");
    char buf[8];
    size_t n;
    if (!f) { printf("cannot write\n"); return 0; }
    WR(f, "xyz");
    fclose(f);
    f = fopen("io_fe.txt", "r");
    n = fread(buf, 1, 8, f);
    printf("fread %u, feof %d\n", (unsigned)n, feof(f) != 0);
    fseek(f, 0, SEEK_SET);
    printf("after fseek, feof %d\n", feof(f) != 0);
    printf("getc %c\n", getc(f));
    fclose(f);
    remove("io_fe.txt");
    return 0;
}
