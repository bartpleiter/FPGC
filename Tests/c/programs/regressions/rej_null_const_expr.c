#include <stdio.h>
int main(void) {
    int x = 4;
    int *p1 = 0 * 7;          /* integer constant expression with value 0 (6.3.2.3p3) */
    int *p2 = (int)0;
    int *p3 = sizeof(int) - 4;
    int *p4 = 1 - 1;
    int *p5 = (0 ? 0 : 0);
    int *q = &x;
    q = 2 - 2;
    printf("%d %d %d %d %d %d\n", p1 == 0, p2 == 0, p3 == 0, p4 == 0, p5 == 0, q == 0);
    printf("%d\n", &x != 3 - 3);
    return 0;
}
