#include <stdio.h>
/* C99 7.19.4.1: remove deletes the named file and returns 0; the file is gone afterwards */
int main(void) {
    FILE *f = fopen("io_rm.txt", "w");
    FILE *g;
    int r;
    if (!f) { printf("cannot write\n"); return 0; }
    fclose(f);
    r = remove("io_rm.txt");
    printf("remove returned %d\n", r);
    g = fopen("io_rm.txt", "r");
    printf("after remove, open %s\n", g ? "succeeds" : "fails");
    if (g) fclose(g);
    return 0;
}
