#include <stdio.h>
int main(void) {
    const char *s = "hello";
    char noterm[3] = { 'x', 'y', 'z' };
    char c;
    printf("[%s] [%10s] [%-10s|] [%.2s] [%.0s] [%8.3s] [%-8.3s|] [%.10s] [%s]\n", s, s, s, s, s, s, s, s, "");
    printf("[%.3s] [%.2s] [%5.1s]\n", noterm, noterm, noterm);
    printf("[%c] [%3c] [%-3c|] [%c%c%c]\n", 'a', 'b', 'c', 'x', 'y' + 256, 'z');
    for (c = 'A'; c < 'A' + 5; c++) printf("%c", c);
    printf("\n[%c]\n", 0);
    printf("[%s and %s] [%5s%-5s|]\n", "one", "two", "ab", "cd");
    return 0;
}
