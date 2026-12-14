#include <stdio.h>
#include <string.h>
/* C99 7.21.5.7: strstr finds the whole needle, or returns NULL (the match must be complete) */
int main(void) {
    char s[] = "hello";
    printf("strstr(hello, hellos) %s\n", strstr(s, "hellos") ? "found" : "null");
    printf("strstr(ab, abc) %s\n", strstr("ab", "abc") ? "found" : "null");
    printf("strstr(aab, aabb) %s\n", strstr("aab", "aabb") ? "found" : "null");
    { const char *h = "aab"; printf("strstr(aab, ab) at %d\n", (int)(strstr(h, "ab") - h)); }
    return 0;
}
