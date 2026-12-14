#include <stdio.h>
#define XS(...) XS2(__VA_ARGS__)
#define XS2(...) #__VA_ARGS__
#define CAT(a, b) a ## b
int main(void)
{
printf("%s\n", XS(CAT(1e+5, 2)));
return 0;
}
