#include "inc/pr.h"
#define WHERE __LINE__
int main(void) {
    const char *f = __FILE__;
    int n = 0;
    while (f[n]) n++;
    pr(__LINE__);
    pr(WHERE);
    pr(__STDC__);
    pr((int)(__STDC_VERSION__ / 100));
    pr(__STDC_HOSTED__);
    pr(sizeof(__DATE__)); pr(sizeof(__TIME__));
    pr(__DATE__[3] == ' ' && __DATE__[6] == ' '); pr(__TIME__[2] == ':' && __TIME__[5] == ':');
    pr(f[n - 1] == 'c' && f[n - 2] == '.');
#line 500
    pr(__LINE__);
    return __LINE__ - 500;
}
