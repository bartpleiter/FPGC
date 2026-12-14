/* bare `aligned` and `aligned()` mean the largest useful
 * alignment (4 on b32, 16 on x86), so only multiples of 4 are printed */
#include <stdio.h>
struct S { char c; } __attribute__((aligned));
struct T { char c; } __attribute__((__aligned__()));
struct U { char a; char b __attribute__((aligned)); };
static char g __attribute__((aligned)) = 'g';
int main(void) {
    struct S s[2];
    printf("%d %d\n", sizeof(struct S) % 4 == 0, sizeof(struct T) % 4 == 0);
    printf("%d %d\n", (int)((char *)&s[1] - (char *)&s[0]) % 4 == 0,
           sizeof(struct U) % 4 == 0);
    printf("%d %c\n", (int)((unsigned long)&g % 4), g);
    return 0;
}
