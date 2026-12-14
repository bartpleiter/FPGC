#include <stdio.h>
#include <stdlib.h>
static char s[820];
int main(void) {
    int i;
    for (i = 0; i < 799; i++) s[i] = '0';
    s[799] = '1';
    s[800] = 0;
    printf("%.3e\n", strtod(s, 0));
    for (i = 0; i < 800; i++) s[i] = '9';
    s[800] = 0;
    printf("%.3e\n", strtod(s, 0));
    for (i = 0; i < 300; i++) s[i] = '0';
    s[300] = '5';
    s[301] = 0;
    printf("%.3e\n", strtod(s, 0));
    return 0;
}
