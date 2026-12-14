#include <stdio.h>
#include <stdlib.h>
#include <errno.h>
int main(void) {
    char *end;
    errno = 0; strtod("1e400", &end);
    printf("overflow %d\n", errno == ERANGE);
    errno = 0; strtod("-1e400", &end);
    printf("overflow- %d\n", errno == ERANGE);
    errno = 0; strtod("1e-400", &end);
    printf("underflow %d\n", errno == ERANGE);
    errno = 0; strtod("1.5", &end);
    printf("ok %d\n", errno);
    return 0;
}
