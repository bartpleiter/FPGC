#include <stdio.h>
/* C99 7.19.4.3: tmpfile returns a stream open for update ("wb+") until closed */
int main(void) {
    FILE *f = tmpfile();
    printf("tmpfile %s\n", f ? "open" : "null");
    if (f) fclose(f);
    return 0;
}
