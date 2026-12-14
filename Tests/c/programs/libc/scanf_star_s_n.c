#include <stdio.h>
int main(void) {
    int n = -1, i = 0;
    int r = sscanf("ab", "%*s%n", &n);
    printf("%d %d\n", r, n);
    r = sscanf("5 6", "%d%*d%d", &i, &n);
    printf("%d %d %d\n", r, i, n);
    return 0;
}
