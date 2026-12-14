#include <stdio.h>
int main(void) {
    unsigned char uc = 1; int x = 1;
    printf("%d\n", (int)sizeof(uc = 300));
    printf("%d %d\n", (int)sizeof(x = 3), x);
    printf("%d\n", uc);
    return 0;
}
