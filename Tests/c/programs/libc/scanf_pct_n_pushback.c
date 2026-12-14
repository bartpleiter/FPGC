#include <stdio.h>
int main(void) {
    int i = 0, n = -1;
    int r = sscanf("  42abc", "%d%n", &i, &n);
    printf("%d %d %d\n", r, i, n);
    r = sscanf("ab  cd", "%s %n", (char[8]){0}, &n);
    printf("%d %d\n", r, n);
    return 0;
}
