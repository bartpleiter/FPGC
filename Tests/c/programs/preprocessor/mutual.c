#include <stdio.h>
#define STR(x) #x
#define XSTR(x) STR(x)
#define ff(x) gg(x)
#define gg(x) ff(x)
int main(void) {
    puts(XSTR(ff(4)));
    return 0;
}
