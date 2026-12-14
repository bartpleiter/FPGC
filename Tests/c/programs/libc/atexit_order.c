/* atexit (C99 7.20.4.2): handlers run in reverse order of registration, after main returns
 * and on exit(); output flushed after them. */
#include <stdio.h>
#include <stdlib.h>
static void a(void) { printf("a\n"); }
static void b(void) { printf("b\n"); }
static void c(void) { printf("c\n"); }
int main(void) {
    if (atexit(a) || atexit(b) || atexit(c)) return 1;
    printf("main\n");
    return 0;
}
