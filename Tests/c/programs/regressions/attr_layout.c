/* aligned raises alignment only; packed accepted where gcc's
 * layout equals b32cc's */
#include <stdio.h>
#include <stddef.h>
struct S { char c; char d; };
typedef struct S T __attribute__((aligned(4)));
typedef char c4 __attribute__((__aligned__(4)));
struct S o __attribute__((aligned(4)));
struct S1 { char m0; };
struct S2 { char c; struct S1 m1 __attribute__((aligned(4))); struct S1 m2; };
struct H { char a; c4 b; T t; };
struct __attribute__((packed)) A { int m0; int m1; };
struct __attribute__((__packed__)) B { short x; short y; } bb;
union U { char a; char b; } __attribute__((aligned(4), packed));
struct E { int i; struct A a; struct B b; };
int main(void) {
    printf("%d %d %d %d\n", (int)sizeof(T), (int)sizeof(c4), (int)sizeof(o),
           (int)((unsigned long)&o % 4));
    printf("%d %d %d\n", (int)offsetof(struct S2, m1), (int)offsetof(struct S2, m2),
           (int)sizeof(struct S2));
    printf("%d %d %d\n", (int)offsetof(struct H, b), (int)offsetof(struct H, t),
           (int)sizeof(struct H));
    printf("%d %d %d\n", (int)sizeof(struct A), (int)sizeof(struct B), (int)sizeof(union U));
    printf("%d %d %d\n", (int)offsetof(struct E, a), (int)offsetof(struct E, b),
           (int)sizeof(struct E));
    bb.y = 7;
    return bb.y == 7 ? 0 : 1;
}
