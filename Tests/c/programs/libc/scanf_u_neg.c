#include <stdio.h>
int main(void) {
    unsigned u = 9;
    int r = sscanf("-1", "%u", &u);
    printf("%d %u\n", r, u);
    return 0;
}
