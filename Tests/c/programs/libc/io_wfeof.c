#include <stdio.h>
/* C99 7.19.7.1 and 7.19.7.10: reading a stream that was opened "w" is an error, not end of file */
int main(void) {
    FILE *f = fopen("io_we.txt", "w");
    int c;
    if (!f) { printf("cannot write\n"); return 0; }
    c = getc(f);
    printf("getc %d, feof %d\n", c, feof(f) != 0);
    fclose(f);
    remove("io_we.txt");
    return 0;
}
