#include <stdio.h>
#include <stdlib.h>
#include "inc/pr.h"
static void deep(int n) { if (n == 0) { prs("leaving"); nl(); exit(7); } deep(n - 1); prs("never"); }
int main(void) {
    prs("start"); nl();
    deep(5);
    return 1;
}
