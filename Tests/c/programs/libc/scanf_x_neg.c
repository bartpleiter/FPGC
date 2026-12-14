#include <stdio.h>
int main(void) {
    int i = 0;
    int r = sscanf("-0x10", "%x", &i);
    printf("%d %d\n", r, i);
    return 0;
}
