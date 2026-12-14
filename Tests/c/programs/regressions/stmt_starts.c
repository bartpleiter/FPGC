#include <stdio.h>
int g;
int f(void) { return ++g; }
int main(void) {
    int x = 3, a[2] = { 0, 0 }, *p = a;
    sizeof((int) 1);
    sizeof x;
    sizeof(int);
    (void)0;
    -x;
    ++x;
    x++;
    *p = 4;
    (*p)++;
    "unused";
    'c';
    5;
    f(), f();
    (f)();
    !x;
    ~x;
    printf("%d %d %d\n", x, a[0], g);
    return 0;
}
