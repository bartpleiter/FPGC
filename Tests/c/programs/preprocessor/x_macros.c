#include "inc/pr.h"
#define COLORS(X) \
    X(RED, 1) \
    X(GREEN, 20) \
    X(BLUE, 300)
#define AS_ENUM(name, v) C_ ## name,
#define AS_VALUE(name, v) v,
#define AS_NAME(name, v) #name,
#define AS_CASE(name, v) case C_ ## name: return v;
enum Color { COLORS(AS_ENUM) C_COUNT };
static const int values[] = { COLORS(AS_VALUE) };
static const char *names[] = { COLORS(AS_NAME) };
static int value_of(enum Color c) {
    switch (c) {
    COLORS(AS_CASE)
    default: return -1;
    }
}
static void prs(const char *s) { while (*s) putchar(*s++); putchar(10); }
int main(void) {
    int i;
    for (i = 0; i < C_COUNT; i++) {
        prs(names[i]);
        pr(values[i]);
        pr(value_of((enum Color)i));
    }
    pr(value_of(C_COUNT));
    return C_COUNT;
}
