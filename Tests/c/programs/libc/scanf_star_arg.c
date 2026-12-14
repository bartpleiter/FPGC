#include <stdio.h>
int main(void) {
    char c[8] = "";
    int r = sscanf("abc", "%*c%c", c);
    printf("%d [%c]\n", r, c[0]);
    return 0;
}
