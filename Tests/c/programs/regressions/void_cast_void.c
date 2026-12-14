/* Duktape (duktape.c:17797): `(void) f()` with f returning void. A cast to void takes an
 * operand of any type, void included (6.5.4p2: "Unless the type name specifies a void type");
 * the value of a void expression is only discarded (6.3.2.2). */
#include <stdio.h>
static int n;
static void bump(void) { n++; }
static void twice(void) { (void) bump(); (void)bump(); }
#define CALL(f) ((void) (f)())
int main(void) {
    (void) bump();
    twice();
    CALL(bump);
    (void) (bump(), 0);
    (void) (n ? bump() : twice());
    (void) (const void) bump();
    printf("%d\n", n);
    return 0;
}
