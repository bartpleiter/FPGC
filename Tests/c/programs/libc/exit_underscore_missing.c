/* _Exit (C99 7.20.4.4): ends the program with the status, without atexit handlers. Whether it
 * flushes open streams is implementation-defined, so the test flushes first. */
#include <stdio.h>
#include <stdlib.h>
static void handler(void) { printf("handler (must not run)\n"); }
int main(void) {
    atexit(handler);
    printf("before\n");
    fflush(stdout);
    _Exit(3);
    return 0;
}
