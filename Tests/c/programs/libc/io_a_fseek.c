#include <stdio.h>
#define WR(f, s) fputs(s, f)
/* C99 7.19.5.3: with "a", every write goes to the end of the file, wherever fseek put the position */
int main(void) {
    FILE *f = fopen("io_af.txt", "w");
    char buf[16];
    size_t n;
    if (!f) { printf("cannot write\n"); return 0; }
    WR(f, "abc");
    fclose(f);
    f = fopen("io_af.txt", "a");
    fseek(f, 0, SEEK_SET);
    WR(f, "Z");
    fclose(f);
    f = fopen("io_af.txt", "r");
    n = fread(buf, 1, sizeof buf, f);
    printf("%u: %.*s\n", (unsigned)n, (int)n, buf);
    fclose(f);
    remove("io_af.txt");
    return 0;
}
