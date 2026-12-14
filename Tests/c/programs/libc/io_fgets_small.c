#include <stdio.h>
#define WR(f, s) fputs(s, f)
/* C99 7.19.7.2: fgets reads at most n-1 characters; with n 1 it stores an empty string and returns s */
int main(void) {
    FILE *f = fopen("io_fg.txt", "w");
    char s[16];
    char *r;
    if (!f) { printf("cannot write\n"); return 0; }
    WR(f, "hello\nworld");
    fclose(f);
    f = fopen("io_fg.txt", "r");
    s[0] = 'x';
    r = fgets(s, 1, f);
    printf("n=1: %s, '%s'\n", r ? "s" : "NULL", r ? s : "");
    r = fgets(s, 2, f);
    printf("n=2: %s, '%s'\n", r ? "s" : "NULL", r ? s : "");
    r = fgets(s, 4, f);
    printf("n=4: '%s'\n", r ? s : "NULL");
    r = fgets(s, 16, f);
    printf("long line: '%s'\n", r ? s : "NULL");
    r = fgets(s, 16, f);
    printf("last, no newline: '%s'\n", r ? s : "NULL");
    r = fgets(s, 16, f);
    printf("at end: %s\n", r ? "s" : "NULL");
    fclose(f);
    remove("io_fg.txt");
    return 0;
}
