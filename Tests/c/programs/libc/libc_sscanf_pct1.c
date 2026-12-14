#include <stdio.h>
/* 7.19.6.2: %1[90-2] stores one character, '1'; %hhi then reads "2", so both conversions match: 2 */
int main(void) {
    char s[8] = "";
    unsigned char v = 0;
    int r = sscanf("12:+", "%1[90-2]%hhi", s, &v);
    printf("r=%d s=%s v=%d\n", r, s, v);
    return 0;
}
