#include <stdio.h>
int main(void) {
    printf("%d %d\n", (int)sizeof("\u00e9"), (int)sizeof("é"));
    return 0;
}
