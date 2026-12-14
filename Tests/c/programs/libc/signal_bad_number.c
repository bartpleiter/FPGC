#include <errno.h>
#include <signal.h>
#include <stdio.h>
int main(void) {
    void (*r)(int);
    errno = 0;
    r = signal(0, SIG_DFL);
    printf("%d %d\n", r == SIG_ERR, errno != 0);
    return 0;
}
