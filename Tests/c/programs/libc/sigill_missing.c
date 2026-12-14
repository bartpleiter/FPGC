#include <signal.h>
#include <stdio.h>
int main(void) {
#ifdef SIGILL
    printf("SIGILL defined\n");
#else
    printf("SIGILL missing\n");
#endif
    return 0;
}
