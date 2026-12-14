#include <stdio.h>
int (*(*deep(int))(char))[3];
int (*(*deep(int n))(char))[3] {
    (void)n;
    return 0;
}
int main(void) {
    int x = ((((((((((1)))))))))) + 2;
    printf("%d\n", x);
    return 0;
}
