#include <stdio.h>
/* C99 7.19.5.3: "wb" and "rb" are the binary forms of "w" and "r"; bytes 0 and 255 come back as written */
int main(void) {
    FILE *f = fopen("io_bin.dat", "wb");
    unsigned char buf[4];
    size_t n;
    if (!f) { printf("cannot write\n"); return 0; }
    fwrite("\0\377\n", 1, 3, f);
    fclose(f);
    f = fopen("io_bin.dat", "rb");
    n = fread(buf, 1, sizeof buf, f);
    printf("%u: %d %d %d\n", (unsigned)n, buf[0], buf[1], buf[2]);
    fclose(f);
    remove("io_bin.dat");
    return 0;
}
