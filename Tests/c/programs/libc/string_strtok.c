#include <stdio.h>
#include <string.h>
#include "inc/pr.h"
int main(void) {
    char s[] = "  one,two;;three , four  ";
    char u[] = "a-b";
    char *p;
    int n = 0;
    for (p = strtok(s, " ,;"); p; p = strtok(NULL, " ,;")) { prs(p); n++; }
    pr(n); nl();
    pr(strtok(NULL, " ") == NULL); nl();
    prs(strtok(u, "-")); prs(strtok(NULL, "")); pr(strtok(NULL, "-") == NULL); nl();
    strcpy(s, ";;;"); pr(strtok(s, ";") == NULL); nl();
    return 0;
}
