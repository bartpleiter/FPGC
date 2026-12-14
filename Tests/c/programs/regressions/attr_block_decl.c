#include <stdio.h>
int main(void) {
    __attribute__((unused)) int x = 1;
    __attribute__((__unused__)) static int y = 2;
    int z __attribute__((unused)) = 3;
    printf("%d %d %d\n", x, y, z);
    return 0;
}
