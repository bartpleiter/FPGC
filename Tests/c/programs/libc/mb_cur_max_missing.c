#include <stdio.h>
#include <stdlib.h>
int main(void) {
#ifdef MB_CUR_MAX
    printf("%d\n", MB_CUR_MAX >= 1);
#else
    printf("no MB_CUR_MAX\n");
#endif
    return 0;
}
