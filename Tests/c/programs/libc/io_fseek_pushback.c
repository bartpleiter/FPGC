#include <stdio.h>
#define WR(f, s) fputs(s, f)
/* C99 7.19.9.2 and 7.19.7.11: a file positioning call discards a pushed-back character */
int main(void) {
    FILE *f = fopen("io_fp.txt", "w");
    int c;
    if (!f) { printf("cannot write\n"); return 0; }
    WR(f, "abcdef");
    fclose(f);
    f = fopen("io_fp.txt", "r");
    c = getc(f);
    ungetc('Z', f);
    fseek(f, 3, SEEK_SET);
    c = getc(f);
    printf("after fseek(3), getc gives %c (want d)\n", c);
    fclose(f);
    remove("io_fp.txt");
    return 0;
}
