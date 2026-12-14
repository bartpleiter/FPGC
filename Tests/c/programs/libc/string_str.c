#include <stdio.h>
#include <string.h>
#include "inc/pr.h"
int main(void) {
    char s[40], t[12];
    const char *h = "the cat sat on the mat";
    int i;
    pr(strlen("")); pr(strlen("hello")); pr(strlen(h)); nl();
    pr(strcpy(s, "abc") == s); prs(s); pr(strcat(s, "def") == s); prs(s); strcat(s, ""); prs(s); nl();
    for (i = 0; i < 12; i++) t[i] = 'Z';
    pr(strncpy(t, "hi", 6) == t); for (i = 0; i < 8; i++) pr(t[i]); nl();
    strncpy(t, "abcdefgh", 4); for (i = 0; i < 6; i++) pr(t[i]); nl();
    strcpy(s, "ab"); strncat(s, "cdefg", 3); prs(s); strncat(s, "xy", 10); prs(s); nl();
    sign(strcmp("abc", "abc")); sign(strcmp("abc", "abd")); sign(strcmp("abd", "abc")); sign(strcmp("ab", "abc")); sign(strcmp("\xc8", "a")); nl();
    sign(strncmp("abcx", "abcy", 3)); sign(strncmp("abcx", "abcy", 4)); sign(strncmp("a", "b", 0)); sign(strncmp("ab", "ab\0x", 9)); nl();
    pr(strchr(h, 'c') - h); pr(strchr(h, 'q') == NULL); pr(strchr(h, '\0') - h); pr(strrchr(h, 't') - h); pr(strrchr(h, '\0') - h); pr(strrchr(h, 'q') == NULL); nl();
    pr(strstr(h, "at") - h); pr(strstr(h, "the m") - h); pr(strstr(h, "") - h); pr(strstr(h, "dog") == NULL); { const char *q = "aab"; pr(strstr(q, "ab") - q); } nl();
    pr(strspn(h, "eht ")); pr(strspn(h, "")); pr(strcspn(h, "sm")); pr(strcspn(h, "")); nl();
    pr(strpbrk(h, "mo") - h); pr(strpbrk(h, "xyz") == NULL); nl();
    return 0;
}
