#include <stdio.h>
#define WR(f, s) fputs(s, f)
/* C99 7.19.7.2: a line longer than n-1 comes in pieces, each ending at n-1 characters */
int main(void) {
    FILE *f = fopen("io_fl.txt", "w");
    char s[6];
    int k;
    if (!f) { printf("cannot write\n"); return 0; }
    WR(f, "0123456789abc\nxy");
    fclose(f);
    f = fopen("io_fl.txt", "r");
    for (k = 0; k < 5; k++) {
        if (fgets(s, sizeof s, f)) printf("[%s]\n", s);
        else printf("NULL\n");
    }
    fclose(f);
    remove("io_fl.txt");
    return 0;
}
