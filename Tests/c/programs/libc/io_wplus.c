#include <stdio.h>
#define WR(f, s) fputs(s, f)
/* C99 7.19.5.3: "w+" opens for update: after writing and fseek, fread reads what was written */
int main(void) {
    FILE *f = fopen("io_wp.txt", "w+");
    char buf[16];
    size_t n;
    if (!f) { printf("cannot open\n"); return 0; }
    WR(f, "hello");
    fseek(f, 0, SEEK_SET);
    n = fread(buf, 1, sizeof buf, f);
    printf("read %u: %.*s\n", (unsigned)n, (int)n, buf);
    fclose(f);
    remove("io_wp.txt");
    return 0;
}
