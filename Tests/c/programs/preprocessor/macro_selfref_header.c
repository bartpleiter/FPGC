/* self-referencing macros from an included header (stb_image's stbi__err). */
#include <stdio.h>
#include "inc/selfref.h"

#define wrap(f, a, b) f(a, b)

int main(void) {
    printf("%d\n", err("a", "b"));
    printf("%d\n", errp("c", "d") == 0);
    printf("%d\n", count);
    printf("%d\n", twice(4));
    printf("%d\n", wrap(err, "e", "f"));
    return 0;
}
