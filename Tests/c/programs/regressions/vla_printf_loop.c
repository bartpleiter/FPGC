#include <stdio.h>
int main(void) {
    int n = 4, i;
    int s[n];
    for (i = 0; i < n; i++) s[i] = i + 1;
    for (i = 0; i < n; i++) printf("%d\n", s[i]);
    return 0;
}
