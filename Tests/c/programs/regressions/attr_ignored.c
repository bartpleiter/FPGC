/* attributes that change neither layout nor meaning are accepted and ignored */
#include <stdio.h>
#include <stdlib.h>
static void die(const char *m) __attribute__((noreturn));
static void die(const char *m) { printf("%s\n", m); exit(0); }
static int sq(int x) __attribute__((const));
static int sq(int x) { return x * x; }
static int logf2(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
static int logf2(const char *fmt, ...) { (void)fmt; return 1; }
__attribute__((unused)) static int spare(void) { return 5; }
static __attribute__((noinline)) int f(int a) { return a + 1; }
static inline __attribute__((always_inline)) int g(int a) { return a * 3; }
struct S { int a; } __attribute__((deprecated));
int main(void) {
    int unused_local __attribute__((unused));
    int *p __attribute__((unused)) = NULL;
    printf("%d %d %d %d\n", sq(7), logf2("x %d", 1), f(2), g(3));
    die("bye");
}
