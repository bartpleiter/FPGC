/* strcpy, strcmp, strlen, strcat over every source and destination alignment and lengths 0-19
   (word-at-a-time versions must agree with the byte loops at every offset). */
#include <stdio.h>
#include <string.h>

static char src[64], dst[64], oth[64];

int main(void) {
    unsigned h = 0;
    int so, dof, len, k, d;
    for (so = 0; so < 4; so++)
        for (dof = 0; dof < 4; dof++)
            for (len = 0; len < 20; len++) {
                memset(src, 'x', sizeof src);
                memset(dst, '#', sizeof dst);
                for (k = 0; k < len; k++)
                    src[so + k] = (char)('a' + (k * 7 + so) % 26);
                src[so + len] = 0;
                strcpy(dst + dof, src + so);
                for (k = 0; k < 32; k++)
                    h = h * 31 + (unsigned char)dst[k];
                h = h * 31 + (unsigned)strlen(dst + dof);
                memcpy(oth + dof, src + so, (size_t)len + 1);
                for (k = 0; k <= len; k++) {
                    oth[dof + k] = (char)(oth[dof + k] + 1);
                    d = strcmp(dst + dof, oth + dof);
                    h = h * 31 + (unsigned)(d < 0 ? 1 : d > 0 ? 2 : 3);
                    oth[dof + k] = (char)(oth[dof + k] - 1);
                }
                h = h * 31 + (unsigned)(strcmp(dst + dof, src + so) == 0);
                oth[dof + len] = 0;
                strcat(oth + dof, "\xe9z");
                h = h * 31 + (unsigned)(strcmp(dst + dof, oth + dof) < 0) + 7 * (unsigned)strlen(oth + dof);
            }
    printf("%08x\n", h);
    return 0;
}
