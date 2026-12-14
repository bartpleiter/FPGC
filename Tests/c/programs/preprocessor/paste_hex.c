#include <stdio.h>
#define cat(a,b) a##b
int main(void) {
    int v = cat(0x,1F);
    printf("%d\n", v);
    return 0;
}
