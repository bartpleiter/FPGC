#include <stdio.h>
#define P(A, B) A ## B ; bob
#define Q(A, B) A ## B + 1
#define CAT3(a, b, c) a ## b ## c
#define STR(x) #x
#define XSTR(x) STR(x)
int main(void) {
    int bob, jim = 21, ab = 5, abc = 7;
    bob = P(jim, ) *= 2;
    printf("%d %d\n", bob, jim);
    printf("%d %d\n", Q(, ab), Q(ab, ));
    printf("%d %d %d\n", CAT3(a, b, c), CAT3(, ab, ), CAT3(a, , bc));
    printf("%s %s\n", XSTR(CAT3(, , )), XSTR(P(, )));
    return 0;
}
