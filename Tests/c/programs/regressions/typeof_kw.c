/* the __typeof GNU keyword, as uthash's DECLTYPE (uthash.h:57) and utlist's LDECLTYPE (utlist.h:76) use it */
#include <stdio.h>
#define DECLTYPE(x) (__typeof(x))
int main(void)
{
    int a = 3;
    int *p = DECLTYPE(&a)(&a);
    printf("%d\n", *p);
    return 0;
}
