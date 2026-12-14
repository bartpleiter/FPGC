/* Lua strings.lua:351: printf's %c with a width and flags (7.19.6.1p6). */
#include <stdio.h>
int main(void) {
    char b[64];
    printf("[%c][%5c][%-5c][%-16c]\n", 'a', 'b', 'c', 'd');
    printf("[%*c][%-*c]\n", 3, 'e', 4, 'f');
    int n = snprintf(b, sizeof b, "%-16c|%3c", 'x', 'y');
    printf("%d [%s]\n", n, b);
    return 0;
}
