#include <stdio.h>
struct d1 { int v; };
struct d2 { struct d1 n; };
struct d3 { struct d2 n; };
struct d4 { struct d3 n; };
struct d5 { struct d4 n; };
struct d6 { struct d5 n; };
struct d7 { struct d6 n; };
struct d8 { struct d7 n; };
struct d9 { struct d8 n; };
int main(void) {
    struct d9 v = { .n.n.n.n.n.n.n.n.v = 7 };
    printf("%d\n", v.n.n.n.n.n.n.n.n.v);
    return 0;
}
