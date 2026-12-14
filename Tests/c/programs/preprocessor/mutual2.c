#include <stdio.h>
#define a(x) b(x)
#define b(x) a(x)
#define STR(x) #x
#define XSTR(x) STR(x)
int main(void) {
    puts(XSTR(a(1)));
    puts(XSTR(b(a)(2)));
    return 0;
}
