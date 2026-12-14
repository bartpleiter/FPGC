#include <stdio.h>
#include <stddef.h>
wchar_t g[] = L"glob";
const wchar_t *gp = L"ptr" L"cat";
int main(void) {
    wchar_t w[] = L"a\tb\x41\101\0z";
    wchar_t c = L'x';
    long e[] = { L'\0', L'\n', L'\\', L'\'', L'"', L'\x7f', L'\xff', L'\x1234', L'\xffffffff', L'\377', L'\777' };
    unsigned i;
    printf("%d %d %d %d\n", (int)sizeof w, (int)sizeof L"ab", (int)sizeof(L'a'), (int)sizeof g);
    for (i = 0; i < sizeof w / sizeof w[0]; i++) printf("%ld ", w[i]);
    printf("\n%ld %ld\n", c, L'A' + 1);
    for (i = 0; i < sizeof e / sizeof e[0]; i++) printf("%ld ", e[i]);
    printf("\n");
    for (i = 0; g[i]; i++) putchar((int)g[i]);
    for (i = 0; gp[i]; i++) putchar((int)gp[i]);
    printf("\n%d %d\n", (int)sizeof(L"x" "yz") / (int)sizeof(wchar_t), (int)(sizeof("x" L"yz") / sizeof(wchar_t)));
    { const long *p = L"hey"; printf("%ld %ld %ld %ld\n", p[0], p[1], p[2], p[3]); }
    return (int)(L'b' - L'a');
}
