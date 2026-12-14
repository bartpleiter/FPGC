#include <stdio.h>
/* 6.10.3.2p2: the body's space before an empty parameter stays */
#define XS2(...) #__VA_ARGS__
#define XS(...) XS2(__VA_ARGS__)
#define F(a, b) [foo a] (x b) a
#define G(a, b, c) <a b c>
#define T(a) x 12 a
#define H(p0, ...) 0x1F O1 ( ( 1e+5, foo p0) y ,x) p0
int main(void) {
    printf("%s\n", XS(F(, 1)));
    printf("%s\n", XS(F(2, )));
    printf("%s\n", XS(F(, )));
    printf("%s\n", XS(G(1, , 3)));
    printf("%s\n", XS(G(, , )));
    printf("%s\n", XS(H( , x 2L)));
    printf("%s\n", XS(T(), y));
    return 0;
}
