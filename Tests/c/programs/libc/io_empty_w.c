#include <stdio.h>
/* C99 7.19.5.3: "w" creates the file, empty or not; reading it back gives end of file at once */
int main(void) {
    FILE *f = fopen("io_ew.txt", "w");
    FILE *g;
    char c[4];
    if (!f) { printf("cannot write\n"); return 0; }
    fclose(f);
    g = fopen("io_ew.txt", "r");
    printf("empty file %s\n", g ? "opens" : "missing");
    if (g) printf("read %u\n", (unsigned)fread(c, 1, 4, g)), fclose(g);
    remove("io_ew.txt");
    return 0;
}
