/* 6.7.5.3p15, 6.2.7p3: a prototype with an unsized array parameter and its definition with a sized one are compatible */
#include <stdio.h>
void show(int (*p)[]);
void show(int (*p)[3]) { printf("%d\n", (*p)[2]); }
int main(void) {
    int r[3] = { 7, 8, 9 };
    show(&r);
    return 0;
}
