/* a cast between a pointer to an object (or void)
 * and a pointer to a function. C99 leaves the result undefined but does not forbid the cast
 * (6.5.4p2 asks only for scalar types; J.5.7 lists it as a common extension); one address
 * space on B32P4, so the bits carry over. Implicit conversions stay refused. */
#include <stdio.h>
typedef double (*unary)(double);
static double twice(double x) { return 2 * x; }
static double square(double x) { return x * x; }
static int answer(void) { return 42; }
struct entry { const char *name; void *fn; };
static struct entry table[] = { { "twice", (void *)twice }, { "square", (void *)square } };
int main(void) {
    void *p = (void *)answer;
    int (*f)(void) = (int (*)(void))p;
    printf("%d\n", f());
    for (unsigned i = 0; i < sizeof table / sizeof table[0]; i++) {
        unary u = (unary)table[i].fn;
        printf("%s %g\n", table[i].name, u(3.5));
    }
    char *c = (char *)twice;
    printf("%d\n", (unary)(void *)c == twice);
    return 0;
}
