#include <stdio.h>
int main(void) {
    char s[8];
    int r = sscanf("", "%[a]", s);
    printf("%d\n", r);
    return 0;
}
