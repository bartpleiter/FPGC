/* ctype.c: the C99 7.20 character classification (C locale, ASCII). */
#include <ctype.h>

int isdigit(int c) { return c >= '0' && c <= '9'; }
int islower(int c) { return c >= 'a' && c <= 'z'; }
int isupper(int c) { return c >= 'A' && c <= 'Z'; }
int isalpha(int c) { return islower(c) || isupper(c); }
int isalnum(int c) { return isalpha(c) || isdigit(c); }
int isspace(int c) {
    return c == ' ' || c == '\t' || c == '\n' || c == '\v' || c == '\f' || c == '\r';
}
int isblank(int c) { return c == ' ' || c == '\t'; } /* C99, for QBE */
int isprint(int c) { return c >= 0x20 && c <= 0x7e; }
int isgraph(int c) { return c >= 0x21 && c <= 0x7e; }
int ispunct(int c) { return isprint(c) && !isalnum(c) && !isspace(c); }
int iscntrl(int c) { return (c >= 0 && c <= 0x1f) || c == 0x7f; }
int isxdigit(int c) {
    return isdigit(c) || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
}

int tolower(int c) {
    if (isupper(c))
        return c - 'A' + 'a';
    return c;
}

int toupper(int c) {
    if (islower(c))
        return c - 'a' + 'A';
    return c;
}
