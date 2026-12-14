#include <stdio.h>
int main(void) {
    double d = -1;
    int r = sscanf("inf", "%lf", &d);
    printf("%d %g\n", r, d);
    r = sscanf("-Infinity", "%lf", &d);
    printf("%d %g\n", r, d);
    r = sscanf("nan", "%lf", &d);
    printf("%d %g\n", r, d);
    return 0;
}
