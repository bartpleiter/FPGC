#include <stdio.h>
typedef unsigned char u8;
static u8 *pats[4] = { (u8 *)"5012", (u8 *)"1234", (u8 *)"-874", (u8 *)"+122" };
int g[4] = { 10, 20, 30, 40 };
struct s { int a, b; } gs = { 7, 8 };
char *cp = (char *)&g[1];
char *cp2 = (char *)g + 4;
const void *vp = (const void *)&gs;
int *ip = (int *)(char *)&g[2];
long *lp = (long *)0;
void *vs[] = { (void *)"x", (void *)g, (void *)(&g[2] + 1), 0 };
int f(void) { return 5; }
int (*fp)(void) = (int (*)(void))f;
int main(void) {
    int i;
    for (i = 0; i < 4; i++) printf("%s ", (char *)pats[i]);
    printf("\n%d %d %d %d %d\n", *(int *)cp, *(int *)cp2, ((const struct s *)vp)->b, *ip, lp == 0);
    printf("%s %d %d %d %d\n", (char *)vs[0], *(int *)vs[1], *(int *)vs[2], vs[3] == 0, fp());
    return 0;
}
