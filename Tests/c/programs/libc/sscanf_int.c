#include <stdio.h>
int main(void) {
    int a = 0, b = 0;
    int n = sscanf("12 34", "%d %d", &a, &b);
    printf("%d %d %d\n", n, a, b);
    return 0;
}
