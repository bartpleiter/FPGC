#include <stdio.h>
/* 6.10.3.2p2: a space before a parameter in the body stays a space in the expansion: the
 * second p0 (the operand of ##, after the digraph <:) loses its leading space in b32cc */
#define STRV(...) #__VA_ARGS__
#define XS2(...) #__VA_ARGS__
#define XS(...) XS2(__VA_ARGS__)
#define F1(p0) q <: p0 <: p0 ## x
#define F2(p0) q < p0 ## x
#define F3(p0) q <: p0 ## x
int main(void)
{
    printf("[%s]\n", XS(F1(bar 12 07)));
    printf("[%s]\n", XS(F2(bar 12 07)));
    printf("[%s]\n", XS(F3(bar 12 07)));
    return 0;
}
