#include <stdio.h>
#define XS(...) XS2(__VA_ARGS__)
#define XS2(...) #__VA_ARGS__
int main(void)
{
#line 437 "dir/x.h"
#line 138
printf("%s\n", XS(__LINE__ __FILE__));
return 0;
}
