#include <stdio.h>
int main(void) {
    short s = 1; char c = 2;
    printf("%d\n", (int)sizeof(s, c));
    printf("%d\n", (int)sizeof(s ? c : s));
    printf("%d\n", (int)sizeof((c = 5)));
    printf("%d\n", c);
    return 0;
}
