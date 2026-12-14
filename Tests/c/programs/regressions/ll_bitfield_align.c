#include <stdio.h>
#include <stddef.h>
/* C99 6.7.2.1p10: the layout of bit-fields is implementation-defined; the reference is gcc -m32 (i386). */
typedef struct { unsigned long long m0 : 3; } T1;
typedef struct { unsigned long long m0 : 37; unsigned short m1 : 3; } T2;
typedef struct { int a; unsigned long long m0 : 3; } T3;
typedef struct { unsigned int m0 : 7; long long m1 : 60; } T4;
int main(void) {
    printf("T1 %d %d\n", (int)sizeof(T1), (int)offsetof(struct { char c; T1 m; }, m));
    printf("T2 %d %d\n", (int)sizeof(T2), (int)offsetof(struct { char c; T2 m; }, m));
    printf("T3 %d %d\n", (int)sizeof(T3), (int)offsetof(struct { char c; T3 m; }, m));
    printf("T4 %d\n", (int)sizeof(T4));
    return 0;
}
