#include <inttypes.h>
#include <stdio.h>
int main(void) {
    uint32_t v = 0;
    if (sscanf("4000000000", "%" SCNu32, &v) == 1)
        printf("%u\n", (unsigned)v);
    return 0;
}
