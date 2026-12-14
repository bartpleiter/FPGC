#include <stdio.h>
/* C99 6.10.1p6: a group whose condition is false is skipped; only directives are processed in it.
 * zlib's deflate.c has "Call UPDATE_HASH() MIN_MATCH-3 more times" under #if MIN_MATCH != 3. */
#define M 3
#define F(a, b, c) ((a) + (b) + (c))
int main(void) {
#if M != 3
    Call F() MIN_MATCH-3 more times
#endif
#if 0
    int x = F(1);
#elif 0
    F(1, 2)
#else
    int x = F(1, 2, 3);
#endif
#ifdef NOT_DEFINED
    F() F(1) F(1, 2, 3, 4)
#endif
    printf("%d\n", x);
    return 0;
}
