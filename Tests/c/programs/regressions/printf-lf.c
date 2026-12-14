/* printf's %Lf. long double has double's size and
 * format here, so %Lf formats the double the value holds. */
#include <stdio.h>

int main(void) {
    char b[64];
    long double x = 31.1L;
    snprintf(b, sizeof b, "%.1Lf", x);
    if (b[0] != '3' || b[1] != '1' || b[2] != '.' || b[3] != '1')
        return 1;
    snprintf(b, sizeof b, "%Lf", 2.5L);
    if (b[0] != '2' || b[1] != '.' || b[2] != '5' || b[3] != 0)
        return 2;
    return 0;
}