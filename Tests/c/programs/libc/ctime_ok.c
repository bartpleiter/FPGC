/* ctime(t) is asctime(localtime(t)) (C99 7.23.3.2) */
#include <stdio.h>
#include <string.h>
#include <time.h>

int main(void) {
    time_t t = (time_t)1234567890L;
    char a[32];
    strcpy(a, asctime(localtime(&t)));
    printf("%d %u\n", strcmp(ctime(&t), a) == 0, (unsigned)strlen(a));
    return 0;
}
