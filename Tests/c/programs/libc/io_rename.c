#include <stdio.h>
/* C99 7.19.4.2: rename returns 0 and the file has the new name */
int main(void) {
    FILE *f = fopen("io_rn1.txt", "w");
    FILE *g;
    int r;
    if (!f) { printf("cannot write\n"); return 0; }
    fclose(f);
    r = rename("io_rn1.txt", "io_rn2.txt");
    printf("rename returned %d\n", r);
    g = fopen("io_rn2.txt", "r");
    printf("new name %s\n", g ? "opens" : "missing");
    if (g) fclose(g);
    remove("io_rn2.txt");
    remove("io_rn1.txt");
    return 0;
}
