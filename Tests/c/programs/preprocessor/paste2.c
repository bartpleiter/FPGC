#include <stdio.h>
#define cat(a,b) a##b
#define XS(x) #x
#define XX(x) XS(x)
int main(void) {
    int a = 3;
    cat(-,-)a;
    printf("%g %d\n", cat(.,5), a);
    printf("%s %s\n", XX(cat(%,:)), XX(cat(<,:)));
    printf("%g\n", cat(1,.5));
    return 0;
}
