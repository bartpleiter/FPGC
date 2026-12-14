#include <stdio.h>
#include <stdlib.h>
#include <string.h>
/* C99 7.19.6.1 (%f with precision 99) and 7.20.1.3 (strtod of a 409-character number):
 * Lua's strings.lua:273 prints a huge double with %.99f and reads it back */
int main(void) {
    static char buf[512];
    double vals[4] = { 1e308, -1e308, 123456789.125, 1e-5 };
    int i;
    for (i = 0; i < 4; i++) {
        int n = sprintf(buf, "%.99f", vals[i]);
        double back = strtod(buf, 0);
        printf("%d len %d back %s first %.20s last %s\n", i, n, back == vals[i] ? "same" : "differs",
               buf, buf + n - 12);
    }
    return 0;
}
