#include <stddef.h>
#include "inc/pr.h"
struct Inner { char c; int arr[4]; };
struct S { char a; short b; int c; struct Inner in[3]; long long d; };
union U { char c; int i; };
char buf[offsetof(struct S, c) + 1];
int main(void) {
    int a[10];
    int *p = &a[7], *q = &a[2];
    ptrdiff_t diff = p - q;
    size_t n = sizeof a;
    void *np = NULL;
    wchar_t w = -1;
    pr(sizeof(size_t)); pr(sizeof(ptrdiff_t)); pr(sizeof(wchar_t)); pr(w < 0);
    pr((size_t)-1 > 0); pr(diff); pr(q - p); pr((int)n); pr(np == 0); pr(NULL == 0);
    pr(offsetof(struct S, a)); pr(offsetof(struct S, b)); pr(offsetof(struct S, c)); pr(offsetof(struct S, in));
    pr(offsetof(struct S, in[2])); pr(offsetof(struct S, in[1].arr[3])); pr(offsetof(struct S, in[2].c)); pr(offsetof(struct S, d));
    pr(offsetof(union U, i)); pr(sizeof buf); pr(sizeof(offsetof(struct S, d))); pr(offsetof(struct Inner, arr) - 1 > 0);
    return offsetof(struct S, d);
}
