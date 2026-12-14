#include <stdio.h>
#define WR(f, s) fputs(s, f)
/* C99 7.19.5.3 (names are the implementation's): "./name" and "name" are the same file on the target (Lua's require uses "./?.lua") */
int main(void) {
    FILE *f = fopen("./io_dot.txt", "w");
    FILE *g;
    if (!f) { printf("cannot write\n"); return 0; }
    WR(f, "x");
    fclose(f);
    g = fopen("io_dot.txt", "r");
    printf("plain name %s\n", g ? "opens" : "missing");
    if (g) fclose(g);
    g = fopen("./io_dot.txt", "r");
    printf("dot name %s\n", g ? "opens" : "missing");
    if (g) fclose(g);
    remove("io_dot.txt");
    return 0;
}
