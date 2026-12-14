/* an anonymous union member (C11 6.7.2.1p13), as tinyexpr's te_expr has it */
#include <stdio.h>
struct s {
    int kind;
    union {
        int a;
        float b;
    };
};
int main(void)
{
    struct s x;
    x.kind = 1;
    x.a = 3;
    printf("%d %d\n", x.kind, x.a);
    return 0;
}
