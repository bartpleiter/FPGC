#include <stdio.h>
#include <time.h>
int main(void) {
    time_t t = 0;
    struct tm *g = gmtime(&t);
    printf("%s", asctime(g));
    return 0;
}
