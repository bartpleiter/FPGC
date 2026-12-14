#include <stdio.h>
#include <string.h>
int main(void) {
    char out[16];
    size_t n = strxfrm(out, "abc", sizeof out);
    printf("%d %s\n", (int)n, out);
    return 0;
}
