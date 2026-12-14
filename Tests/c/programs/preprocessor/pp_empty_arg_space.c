#include <stdio.h>
/* 6.10.3.2p2: the body's space before '-' stays in the expansion when the parameter before it is empty */
#define XS2(...) #__VA_ARGS__
#define XS(...) XS2(__VA_ARGS__)
#define F2(p0) p0 -
int main(void)
{
    printf("[%s]\n", XS(a (F2() y)));
    printf("[%s]\n", XS(F2() y));
    return 0;
}
