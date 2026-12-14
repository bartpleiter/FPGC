/* string.c: the C99 7.21 memory and string functions. */
#include <string.h>
#include <stdlib.h>

/* a struct assignment of <= 16 words compiles to b32cc's M_MEMCPY,
   which expands to offset-addressed reads and writes: two instructions per
   word, half the per-word cost of pointer copies (frame.c numbers the loop
   only past 16 units). 64 bytes per assignment: Doom's 320-byte screen
   copy is five of them. */
typedef struct {
    unsigned w[16];
} blk16;

void *memcpy(void *dest, const void *src, size_t n) {
    unsigned char *d = dest;
    const unsigned char *s = src;
    size_t i = 0;
    /* Word copies need both addresses 4-aligned: when the two
       alignments differ the byte loop stays (a shift-merge word loop costs
       about as much as it saves). */
    if (((unsigned)d ^ (unsigned)s) & 3u) {
        while (i < n) {
            d[i] = s[i];
            i++;
        }
        return dest;
    }
    /* byte head until the destination is aligned */
    while (i < n && (((unsigned)d + i) & 3u)) {
        d[i] = s[i];
        i++;
    }
    /* the body: 64-byte struct copies while at least that many words
       remain, then eight words per iteration through two pointers */
    {
        unsigned *wd = (unsigned *)(d + i);
        const unsigned *ws = (const unsigned *)(s + i);
        size_t m = (n - i) >> 2;
        while (m >= 16) {
            *(blk16 *)wd = *(const blk16 *)ws;
            wd += 16;
            ws += 16;
            m -= 16;
        }
        while (m >= 8) {
            wd[0] = ws[0];
            wd[1] = ws[1];
            wd[2] = ws[2];
            wd[3] = ws[3];
            wd[4] = ws[4];
            wd[5] = ws[5];
            wd[6] = ws[6];
            wd[7] = ws[7];
            wd += 8;
            ws += 8;
            m -= 8;
        }
        while (m > 0) {
            *wd++ = *ws++;
            m--;
        }
        i += (n - i) & ~3u;
    }
    /* byte tail */
    while (i < n) {
        d[i] = s[i];
        i++;
    }
    return dest;
}

/* mempcpy, like memcpy but returns the address just past the copy
   (torture string-opt-18 declared it) */
void *mempcpy(void *dest, const void *src, size_t n) {
    return (unsigned char *)memcpy(dest, src, n) + n;
}

void *memmove(void *dest, const void *src, size_t n) {
    unsigned char *d = dest;
    const unsigned char *s = src;
    size_t i;
    if (d < s)
        return memcpy(d, s, n); /* forward: the memcpy body is safe here */
    if (d == s || n == 0)
        return dest;
    if ((((unsigned)d ^ (unsigned)s) & 3u) == 0) {
        /* backward, both 4-aligned together: tail bytes to the top
           alignment, word body downwards, head bytes */
        i = n;
        while (i > 0 && (((unsigned)s + i) & 3u)) {
            i--;
            d[i] = s[i];
        }
        while (i >= 4) {
            i -= 4;
            *(unsigned *)(d + i) = *(const unsigned *)(s + i);
        }
        while (i > 0) {
            i--;
            d[i] = s[i];
        }
        return dest;
    }
    i = n;
    while (i > 0) {
        i--;
        d[i] = s[i];
    }
    return dest;
}

void *memset(void *s, int c, size_t n) {
    unsigned char *p = s;
    size_t i = 0;
    /* byte head until 4-aligned, one word of the repeated byte, tail */
    while (i < n && (((unsigned)p + i) & 3u)) {
        p[i] = (unsigned char)c;
        i++;
    }
    {
        unsigned w = (unsigned)(unsigned char)c * 0x01010101u;
        unsigned *wp = (unsigned *)(p + i);
        size_t m = (n - i) >> 2;
        while (m >= 8) { /* eight words per iteration (as memcpy) */
            wp[0] = w;
            wp[1] = w;
            wp[2] = w;
            wp[3] = w;
            wp[4] = w;
            wp[5] = w;
            wp[6] = w;
            wp[7] = w;
            wp += 8;
            m -= 8;
        }
        while (m > 0) {
            *wp++ = w;
            m--;
        }
        i += (n - i) & ~3u;
    }
    while (i < n) {
        p[i] = (unsigned char)c;
        i++;
    }
    return s;
}

int memcmp(const void *a, const void *b, size_t n) {
    const unsigned char *x = a, *y = b;
    size_t i;
    for (i = 0; i < n; i++) {
        if (x[i] != y[i])
            return (int)x[i] - (int)y[i];
    }
    return 0;
}

void *memchr(const void *s, int c, size_t n) {
    const unsigned char *p = s;
    size_t i;
    for (i = 0; i < n; i++)
        if (p[i] == (unsigned char)c)
            return (void *)(p + i);
    return NULL;
}

size_t strlen(const char *s) {
    size_t n = 0;
    while (s[n])
        n++;
    return n;
}

/* Byte at a time, unlike memcpy. */
char *strcpy(char *dest, const char *src) {
    char *d = dest;
    while ((*d++ = *src++) != '\0')
        ;
    return dest;
}

/* C99 7.24.4.4.5 strxfrm; the C locale has no transformation, so it
   is strncpy plus the length the transformed string would have. */
size_t strxfrm(char *dest, const char *src, size_t n) {
    size_t len = 0, c;
    while (src[len])
        len++;
    if (n > 0) {
        c = n - 1 < len ? n - 1 : len;
        memcpy(dest, src, c);
        dest[c] = '\0';
    }
    return len;
}

char *strncpy(char *dest, const char *src, size_t n) {
    size_t i;
    for (i = 0; i < n; i++) {
        dest[i] = src[i];
        if (src[i] == '\0')
            break;
    }
    for (; i < n; i++)
        dest[i] = '\0';
    return dest;
}

char *strcat(char *dest, const char *src) {
    char *d = dest + strlen(dest);
    while ((*d++ = *src++) != '\0')
        ;
    return dest;
}

char *strncat(char *dest, const char *src, size_t n) {
    char *d = dest + strlen(dest);
    size_t i;
    for (i = 0; i < n && src[i]; i++)
        d[i] = src[i];
    d[i] = '\0';
    return dest;
}

/* strdup lives in its own file (strdup.c), so an archive link takes it only when the
   program does not define it itself. */

int strcoll(const char *a, const char *b) { return strcmp(a, b); } /* the "C" locale */
char *strerror(int e) { /* a message per errno value; only EDOM's text is checked */
    static const int n[] = {2, 12, 13, 21, 30, 33, 34, 36, 38, 84};
    static const char *m[] = {"No such file or directory", "Out of memory", "Permission denied",
        "Is a directory", "Read-only file system", "Domain error", "Result not representable",
        "File name too long", "Function not implemented", "Invalid multibyte sequence"};
    int i = sizeof n / sizeof *n;
    while (--i >= 0 && n[i] != e) ;
    return (char *)(i < 0 ? "Unknown error" : m[i]);
}
int strcmp(const char *a, const char *b) {
    while (*a && *a == *b) {
        a++;
        b++;
    }
    return (int)(unsigned char)*a - (int)(unsigned char)*b;
}

int strncmp(const char *a, const char *b, size_t n) {
    size_t i;
    for (i = 0; i < n; i++) {
        if (a[i] != b[i])
            return (int)(unsigned char)a[i] - (int)(unsigned char)b[i];
        if (a[i] == '\0')
            return 0;
    }
    return 0;
}

char *strchr(const char *s, int c) {
    for (; *s; s++)
        if (*s == (char)c)
            return (char *)s;
    if (*s == (char)c)
        return (char *)s;
    return NULL;
}

char *strrchr(const char *s, int c) {
    const char *last = NULL;
    for (; *s; s++)
        if (*s == (char)c)
            last = s;
    if (*s == (char)c)
        last = s;
    return (char *)last;
}

char *strstr(const char *s, const char *find) {
    size_t m = strlen(find);
    const char *p = s;
    if (!*find)
        return (char *)s;
    for (; *p; p++) {
        size_t i;
        for (i = 0; i < m; i++)
            if (p[i] != find[i])
                break;
        if (i == m) /* all m matched; the old test took the haystack ending
                     * mid-compare for a match (strstr("ab", "abc") "found") */
            return (char *)p;
    }
    return NULL;
}

static int in_set(int c, const char *set) {
    for (; *set; set++)
        if (*set == (char)c)
            return 1;
    return 0;
}

size_t strspn(const char *s, const char *set) {
    size_t i = 0;
    while (s[i] && in_set((unsigned char)s[i], set))
        i++;
    return i;
}

size_t strcspn(const char *s, const char *set) {
    size_t i = 0;
    while (s[i] && !in_set((unsigned char)s[i], set))
        i++;
    return i;
}

char *strpbrk(const char *s, const char *set) {
    for (; *s; s++)
        if (in_set((unsigned char)*s, set))
            return (char *)s;
    return NULL;
}

char *strtok(char *s, const char *delim) {
    static char *next;
    char *start;
    if (s)
        next = s;
    while (*next && in_set((unsigned char)*next, delim))
        next++;
    start = next;
    while (*next && !in_set((unsigned char)*next, delim))
        next++;
    if (start == next)
        return NULL; /* no token (all delimiters, or the end) */
    if (*next) {
        *next = '\0';
        next++;
    }
    return start;
}
