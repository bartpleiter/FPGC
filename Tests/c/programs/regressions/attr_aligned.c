/* __attribute__((aligned(N))) with N up to 4 raises the alignment of a type, a member or an object */
#include <stdio.h>
#include <stddef.h>
struct A { char c; char x __attribute__((aligned(4))); char d; };
struct B { char c; } __attribute__((aligned(4)));
typedef short S4 __attribute__((aligned(4)));
struct C { char c; S4 v; char e; };
struct D { char c; struct B b; char s; };
static char g1;
static char g2 __attribute__((aligned(4))) = 7;
static char g3[3] __attribute__((aligned(4))) = "ab";
int main(void) {
    char l1;
    char l2 __attribute__((aligned(4))) = 3;
    printf("A %u %u %u\n", (unsigned)sizeof(struct A), (unsigned)offsetof(struct A, x), (unsigned)offsetof(struct A, d));
    printf("B %u\n", (unsigned)sizeof(struct B));
    printf("C %u %u %u\n", (unsigned)sizeof(struct C), (unsigned)offsetof(struct C, v), (unsigned)offsetof(struct C, e));
    printf("D %u %u %u\n", (unsigned)sizeof(struct D), (unsigned)offsetof(struct D, b), (unsigned)offsetof(struct D, s));
    printf("g %d %d %d %s\n", (int)((unsigned long)&g2 % 4), (int)((unsigned long)g3 % 4), g2, g3);
    printf("l %d %d\n", (int)((unsigned long)&l2 % 4), l2);
    (void)g1; (void)l1;
    return 0;
}
