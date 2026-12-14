#include <stdio.h>
#define line 1000
#define NAME "named.c"
int main(void) {
#line line
    int a = __LINE__;
#line 2000 NAME
    int b = __LINE__;
    const char *f = __FILE__;
#define L2(x) x ## 5
#line L2(30)
    int c = __LINE__;
    printf("%d %d %s %d\n", a, b, f, c);
    return 0;
}
