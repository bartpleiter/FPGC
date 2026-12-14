#include <stdio.h>
#define WR(f, s) fputs(s, f)
/* C99 7.19.7.11: a successful ungetc decrements the file position indicator, so ftell is one less */
int main(void) {
    FILE *f = fopen("io_ut.txt", "w");
    int c;
    if (!f) { printf("cannot write\n"); return 0; }
    WR(f, "abcdef");
    fclose(f);
    f = fopen("io_ut.txt", "r");
    c = getc(f);
    printf("getc %c ftell %ld\n", c, ftell(f));
    ungetc(c, f);
    printf("after ungetc ftell %ld\n", ftell(f));
    c = getc(f);
    printf("getc again %c ftell %ld\n", c, ftell(f));
    fclose(f);
    remove("io_ut.txt");
    return 0;
}
