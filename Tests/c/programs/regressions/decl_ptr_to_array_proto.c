#include <stdio.h>
int (*row(int))[3];
int (*row(int n))[3] {
    static int a[3] = { 1, 2, 3 };
    (void)n;
    return &a;
}
int main(void) {
    int (*p)[3] = row(0);
    printf("%d\n", (*p)[1]);
    return 0;
}
