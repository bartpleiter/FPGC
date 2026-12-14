/* stdio.c: character output and the standard streams. stdout via __b32_putc (the UART); stderr discards; stdin is at end of file. */
#include <stdio.h>
#include <stdarg.h>
#include <errno.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
extern int __b32_putc(int c);  /* b32cc's runtime: write the byte to the UART */
extern void __b32_exit(int status); /* b32cc's runtime: end the program */
extern int __b32_disk_present(void); /* disk.c: is there a RAM disk at 0x03000000 */
extern const unsigned char *__b32_disk_lookup(const char *name, size_t *size);
extern char *__b32_normpath(const char *path, char *out, size_t n);
struct wr {
    struct wr *next;
    char *name;
    char *buf;
    size_t len, cap;
};
struct __b32_file {
    int kind;                  /* 0 standard, 1 read, 2 write, 3 memstream */
    const unsigned char *data; /* kind 1: the bytes to read */
    size_t size, pos;          /* kind 1 */
    struct wr *wr;             /* kind 2 */
    char *buf;                 /* kind 3 */
    size_t len, cap;
    char **bufp;
    size_t *sizep;
    int push, pushed;          /* ungetc: one pushed-back character */
    int eof;                   /* feof: set when a read reached the end */
    int rd, app, err;          /* kind 2 is readable ("+" in the mode), "a" writes at the
                                * end, and err is the error indicator ferror reports */
};

static struct __b32_file __b32_stdin, __b32_stdout, __b32_stderr;
FILE *stdin = &__b32_stdin;
FILE *stdout = &__b32_stdout;
FILE *stderr = &__b32_stderr;

static struct wr *__b32_written; /* the files opened for writing, by name */
static struct wr *__b32_find_wr(const char *name) {
    struct wr *w;
    for (w = __b32_written; w; w = w->next)
        if (!strcmp(w->name, name))
            return w;
    return 0;
}
/* The UART takes (stream, byte) pairs when a RAM disk is there, single bytes when not
 * (commit 5c786b2); which one it is never changes, so the check is done once. */
int __b32_paired; int __b32_stdredir; /* 0/1/2 not checked, pairs, single; stdredir: stdout redirected */
int __b32_uart_check(void) { /* the cold half: runs once per program */
    return __b32_paired = __b32_disk_present() ? 1 : 2;
}
static int uart_putc(int stream, int c) {
    int p = __b32_paired;
    if (!p)
        p = __b32_uart_check();
    if (p == 1)
        __b32_putc(stream);
    return __b32_putc(c & 0xFF);
}
static char *__b32_grow(char *buf, size_t *capp, size_t need) {
    size_t c = *capp ? *capp : 256;
    while (c < need)
        c *= 2;
    {
        char *b = realloc(buf, c);
        if (b)
            *capp = c;
        return b;
    }
}
/* room for n bytes at `at` in a written file's buffer: grow it, and zero the gap
   between the old end and `at` (a seek past the end is nulls once written to). On a failed
   realloc the old buffer stays (item 9: the callers used to drop it). */
static int wr_reserve(struct wr *w, size_t at, size_t n) {
    size_t need = at + n;
    if (need > w->cap) {
        char *b = __b32_grow(w->buf, &w->cap, need);
        if (!b)
            return -1;
        w->buf = b;
    }
    if (need > w->len) { /* a patch inside the file does not cut its end off */
        memset(w->buf + w->len, 0, need - w->len);
        w->len = need;
    }
    return 0;
}

static void buf_putc(struct __b32_file *f, int c) {
    if (f->len + 1 > f->cap) {
        char *b = __b32_grow(f->buf, &f->cap, f->len + 1);
        if (!b)
            return;
        f->buf = b;
    }
    f->buf[f->len++] = c;
}

static int fputc_slow(int c, FILE *f) { /* everything but stdout, out of line so fputc's frame stays small */
    if (f == stderr) { /* stderr only reaches the UART in paired mode; without a disk it is dropped */
        int p = __b32_paired;
        if (!p)
            p = __b32_uart_check();
        if (p == 1)
            uart_putc(2, c);
        return (unsigned char)c;
    }
    if (f) {
        if (f->kind == 2) { /* the stream's position, and the uart only with a disk */
            struct wr *w = f->wr;
            size_t at = f->app ? w->len : f->pos;
            if (wr_reserve(w, at, 1) == 0)
                w->buf[at] = (char)c;
            else
                f->err = 1;
            f->pos = at + 1;
            { /* uart_putc inlined -- written files pay it per byte */
                int p = __b32_paired;
                if (!p)
                    p = __b32_uart_check();
                if (p == 1) { /* the bytes of a file never reach stdout */
                    __b32_putc(3);
                    __b32_putc(c & 0xFF);
                }
            }
            return (unsigned char)c;
        }
        if (f->kind == 3)
            buf_putc(f, c);
    }
    return (unsigned char)c;
}

int fputc(int c, FILE *f) {
    if (f == stdout && f->kind == 0) { /* the hot path: inlined, so one byte costs the old fputc's work */
        int p = __b32_paired;
        if (!p)
            p = __b32_uart_check();
        if (p == 1)
            __b32_putc(1);
        return __b32_putc(c & 0xFF);
    }
    if (f && f->kind == 2) { /* one byte to a written file; at the stream's position */
        struct wr *w = f->wr;
        size_t at = f->app ? w->len : f->pos;
        if (wr_reserve(w, at, 1) == 0)
            w->buf[at] = (char)c;
        else
            f->err = 1;
        f->pos = at + 1;
        if ((__b32_paired ? __b32_paired : __b32_uart_check()) == 1) {
            __b32_putc(3);
            __b32_putc(c & 0xFF);
        }
        return (unsigned char)c;
    }
    return fputc_slow(c, f);
}

int putchar(int c) { /* stdout, without fputc's frame */
    if (__b32_stdredir)
        return fputc(c, stdout);
    int p = __b32_paired;
    if (!p)
        p = __b32_uart_check();
    if (p == 1)
        __b32_putc(1);
    return __b32_putc(c & 0xFF);
}
int putc(int c, FILE *f) { return fputc(c, f); }

/* a whole string into the write buffer at once, then the uart pairs */
void b32_wr_n(const char *s, size_t n, FILE *f) {
    if (!f || f->kind != 2) {
        while (n--)
            fputc((unsigned char)*s++, f);
        return;
    }
    struct wr *w = f->wr;
    size_t at = f->app ? w->len : f->pos; /* at the stream's position */
    if (wr_reserve(w, at, n) == 0)
        memcpy(w->buf + at, s, n);
    else
        f->err = 1;
    f->pos = at + n;
    if ((__b32_paired ? __b32_paired : __b32_uart_check()) == 1) /* never without a disk */
        for (size_t i = n; i; i--) {
            __b32_putc(3);
            __b32_putc((unsigned char)*s++);
        }
}

int fputs(const char *s, FILE *f) {
    if (f == stdout && f->kind == 0) { /* stdout: the pairing check once for the whole string */
        int p = __b32_paired;
        if (!p)
            p = __b32_uart_check();
        while (*s) {
            if (p == 1)
                __b32_putc(1);
            __b32_putc((unsigned char)*s++);
        }
        return 0;
    }
    if (f && f->kind == 2)
        return b32_wr_n(s, strlen(s), f), 0;
    while (*s) {
        fputc(*s, f);
        s++;
    }
    return 0;
}

int puts(const char *s) {
    fputs(s, stdout);
    putchar('\n');
    return 0;
}

int fflush(FILE *f) { (void)f; return 0; }
int getchar(void) { return EOF; }
int fgetc(FILE *f) {
    if (f && f->pushed) { int c = f->push; f->pushed = 0; return c; }
    if (f && f->kind == 2) { /* an update-mode file reads its own bytes back */
        if (!f->rd) { /* item 6: reading a write-only stream is an error, not the end */
            f->err = 1;
            return EOF;
        }
        if (f->pos >= f->wr->len) {
            f->eof = 1;
            return EOF;
        }
        return (unsigned char)f->wr->buf[f->pos++];
    }
    if (!f || f->kind != 1 || f->pos >= f->size) {
        if (f)
            f->eof = 1;
        return EOF;
    }
    return f->data[f->pos++];
}
int ungetc(int c, FILE *f) { if (f && c != EOF) { f->push = c; f->pushed = 1; f->eof = 0; } return c; } /* one character back; a successful ungetc clears the end-of-file indicator (7.19.7.11) */
int ferror(FILE *f) { return f && f->err; } /* the error indicator */
int feof(FILE *f) { return f && f->eof; }
void clearerr(FILE *f) { if (f) f->eof = f->err = 0; }
int setvbuf(FILE *f, char *b, int m, size_t n) { (void)f; (void)b; (void)m; (void)n; return 0; }
FILE *tmpfile(void) { /* an unnamed update-mode stream; fclose drops it */
    struct wr *w = calloc(1, sizeof *w);
    struct __b32_file *f;
    if (!w)
        return NULL;
    f = calloc(1, sizeof *f); /* zero, so no field is malloc garbage */
    if (!f) {
        free(w);
        return NULL;
    }
    f->kind = 2;
    f->wr = w; /* no name: it stays out of __b32_written */
    f->rd = 1;
    f->pushed = 0;
    f->eof = 0;
    f->err = 0;
    return f;
}
char *tmpnam(char *s) { /* a name, not a file (there is no writable /tmp) */
    static char b[L_tmpnam]; if (!s) s = b;
    strcpy(s, "b32tmp"); return s;
}
void perror(const char *s) { /* the errno number, as text, on stderr */
    if (s && s[0]) { fputs(s, stderr); fputs(": ", stderr); }
    fprintf(stderr, "%d\n", errno);
}
int getc(FILE *f) { return fgetc(f); }

char *fgets(char *s, int n, FILE *f) {
    int i = 0, c;
    if (!f || n <= 0)
        return NULL;
    if (n == 1) { /* C99 7.19.7.2 -- one is the null byte, and s comes back */
        s[0] = 0;
        return s;
    }
    while (i < n - 1 && (c = fgetc(f)) != EOF) {
        s[i++] = c;
        if (c == '\n')
            break;
    }
    if (!i)
        return NULL;
    s[i] = 0;
    return s;
}
char *gets(char *s) { return fgets(s, 1 << 30, stdin); }
/* assert.h's __b32_assert_fail: print the failure to stdout, exit 134. */
static void print_int(int n) {
    char d[12];
    int i = 0;
    if (n < 0) {
        putchar('-');
        n = -n;
    }
    do {
        d[i++] = (n % 10) + '0';
        n /= 10;
    } while (n);
    while (i)
        putchar(d[--i]);
}

FILE *fopen(const char *path, const char *mode) {
    char name[512];
    struct __b32_file *f;
    size_t size = 0;
    const unsigned char *data;
    if (!__b32_normpath(path, name, sizeof name)) {
        errno = ENAMETOOLONG;
        return NULL;
    }
    if (mode[0] == 'w' || mode[0] == 'a' || (mode[0] == 'r' && strchr(mode, '+'))) {
        /* the update modes, one stream over the file's bytes */
        struct wr *w = __b32_find_wr(name);
        if (!w) {
            w = calloc(1, sizeof *w);
            if (!w)
                return NULL;
            w->name = malloc(strlen(name) + 1);
            if (!w->name) {
                free(w);
                return NULL;
            }
            strcpy(w->name, name);
            if (mode[0] == 'r') { /* "r+" starts from what is on disk; a name nowhere is
                                     ENOENT, as fopen("r") says */
                size_t dsz = 0;
                const unsigned char *d = __b32_disk_lookup(name, &dsz);
                if (!d) {
                    free(w->name);
                    free(w);
                    errno = ENOENT;
                    return NULL;
                }
                w->buf = malloc(dsz + 1);
                if (!w->buf) {
                    free(w->name);
                    free(w);
                    errno = ENOMEM;
                    return NULL;
                }
                memcpy(w->buf, d, dsz);
                w->len = w->cap = dsz;
            }
            w->next = __b32_written;
            __b32_written = w;
        }
        f = calloc(1, sizeof *f); /* as above */
        if (!f)
            return NULL;
        f->kind = 2;
        f->wr = w;
        f->rd = strchr(mode, '+') != 0;
        f->app = mode[0] == 'a';
        f->pushed = 0;
        f->eof = 0; /* malloc does not zero it, and feof read the garbage */
        f->err = 0;
        if (mode[0] == 'w')
            w->len = 0; /* "w" truncates */
        f->pos = mode[0] == 'a' ? w->len : 0; /* "a" writes at the end, the rest at 0 */
        return f;
    }
    data = __b32_disk_lookup(name, &size); /* a written name reads back first */
    if (!data) {
        struct wr *w = __b32_find_wr(name);
        if (w) {
            data = (const unsigned char *)w->buf;
            size = w->len;
            if (!data)
                data = (const unsigned char *)""; /* a file written with nothing in it */
        }
    }
    if (!data) {
        errno = ENOENT;
        return NULL;
    }
    f = calloc(1, sizeof *f); /* zero the whole struct; malloc left garbage in err */
    if (!f)
        return NULL;
    f->kind = 1;
    f->data = data;
    f->size = size;
    f->pos = 0;
    f->pushed = 0;
    f->eof = 0; /* as above */
    f->err = 0; /* a fresh stream has a clear error indicator */
    return f;
}

FILE *freopen(const char *path, const char *mode, FILE *f) { /* redirect a standard stream */
    FILE *g = fopen(path, mode);
    if (g && f) { *f = *g; if (f == stdout) __b32_stdredir = 1; return f; }
    return g;
}

int fclose(FILE *f) {
    if (!f)
        return -1;
    if (f->kind == 3) { /* the memstream's buffer goes to its caller */
        char *b = __b32_grow(f->buf, &f->cap, f->len + 1);
        if (!b)
            return -1;
        b[f->len] = 0;
        if (f->bufp)
            *f->bufp = b;
        if (f->sizep)
            *f->sizep = f->len;
    }
    if (f->kind == 2 && f->wr && !f->wr->name) { /* an unnamed stream (tmpfile) is gone */
        free(f->wr->buf);
        free(f->wr);
    }
    free(f); /* a written file's bytes stay in __b32_written for the read-back */
    return 0;
}

/* remove() and rename(): they work on the files the
 * program can see. A file written this run lives in __b32_written and can be unlinked
 * or renamed there; the RAM disk itself is read-only, so a name only there fails
 * with EROFS and one nowhere with ENOENT. A removed file's bytes stay: an open
 * FILE may still point at them. */
static struct wr *__b32_unlink(const char *name)
{
    struct wr **p = &__b32_written;
    while (*p) {
        if (!strcmp((*p)->name, name)) {
            struct wr *w = *p;
            *p = w->next;
            return w;
        }
        p = &(*p)->next;
    }
    return 0;
}

int remove(const char *path)
{
    char name[512];
    size_t size;
    if (!__b32_normpath(path, name, sizeof name)) {
        errno = ENAMETOOLONG;
        return -1;
    }
    if (__b32_unlink(name))
        return 0;
    if (__b32_disk_lookup(name, &size)) {
        errno = EROFS;
        return -1;
    }
    errno = ENOENT;
    return -1;
}

int rename(const char *from, const char *to)
{
    char a[512], b[512];
    char *n;
    size_t size;
    struct wr *w;
    if (!__b32_normpath(from, a, sizeof a) || !__b32_normpath(to, b, sizeof b)) {
        errno = ENAMETOOLONG;
        return -1;
    }
    w = __b32_find_wr(a);
    if (!w) {
        if (__b32_disk_lookup(a, &size)) {
            errno = EROFS;
            return -1;
        }
        errno = ENOENT;
        return -1;
    }
    if (!__b32_unlink(b) && __b32_disk_lookup(b, &size)) { /* the target goes, or is nowhere */
        errno = EEXIST;
        return -1;
    }
    n = malloc(strlen(b) + 1);
    if (!n) {
        errno = ENOMEM;
        return -1;
    }
    strcpy(n, b);
    free(w->name);
    w->name = n;
    return 0;
}

size_t fread(void *p, size_t s, size_t n, FILE *f) {
    size_t i, m, k = 0;
    char *out = (char *)p;
    const unsigned char *src;  /* a kind-2 stream reads its own bytes back */
    size_t size;
    if (!f || s == 0)
        return 0;              /* C99 7.19.8.1: the number of whole items read */
    if (n == 0)
        return 0;
    if (f->kind == 1) {
        src = f->data;
        size = f->size;
    } else if (f->kind == 2 && f->rd) {
        src = (const unsigned char *)f->wr->buf;
        size = f->wr->len;
    } else {
        if (f && f->kind == 2)
            f->err = 1;        /* a write-only stream cannot be read: the error indicator */
        return 0;
    }
    if (f->pushed) {           /* a pushed-back character comes first; the file position stays (7.19.7.11) */
        *out++ = (char)f->push;
        f->pushed = 0;
        k = 1;
        if (--n == 0)
            return 1;
    }
    m = (size - f->pos) / s; /* whole items the file still holds */
    i = n < m ? n : m;
    if (i) {
        memcpy(out, (const char *)src + f->pos, i * s);
        f->pos += i * s;
    }
    if (i < n)
        f->eof = 1;            /* the request went unfilled: a read reached the end (7.19.8.1) */
    return k + i;
}

size_t fwrite(const void *p, size_t s, size_t n, FILE *f) {
    const unsigned char *b = p;
    size_t i, m = s * n;
    for (i = 0; i < m; i++)
        fputc(b[i], f);
    return n;
}

int fseek(FILE *f, long off, int whence) {
    long pos;
    if (!f)
        return -1;
    if (f->kind == 1) {
        pos = whence == SEEK_SET ? off
            : whence == SEEK_CUR ? (long)f->pos + off
            : whence == SEEK_END ? (long)f->size + off
                                 : -1;
        if (pos < 0)
            return -1;
        f->pos = (size_t)pos;
        f->pushed = 0; /* a seek drops the pushed-back character and the end */
        f->eof = 0;
        return 0;
    }
    if (f->kind == 2) { /* a position like kind 1's; a write there patches
                           what is there and does not cut the rest of the file off */
        struct wr *w = f->wr;
        pos = whence == SEEK_SET ? off
            : whence == SEEK_CUR ? (long)f->pos + off
            : whence == SEEK_END ? (long)w->len + off
                                 : -1;
        if (pos < 0)
            return -1;
        f->pos = (size_t)pos;
        f->pushed = 0;
        f->eof = 0;
        return 0;
    }
    return -1;
}

long ftell(FILE *f) {
    if (!f)
        return -1;
    if (f->kind == 1 || f->kind == 2)
        return (long)f->pos - f->pushed; /* a pushed-back character is not read yet */
    if (f->kind == 3)
        return (long)f->len;
    return -1;
}

/* C99 7.19.9.4 fgetpos/fsetpos; fpos_t is a long here. */
int fgetpos(FILE *f, fpos_t *pos) {
    long p;
    if (!f || !pos)
        return -1;
    p = ftell(f);
    *pos = p < 0 ? 0 : p; /* stdin sits at end of file; glibc still succeeds */
    return 0;
}

int fsetpos(FILE *f, const fpos_t *pos) {
    if (!f || !pos)
        return -1;
    return fseek(f, *pos, SEEK_SET);
}

void rewind(FILE *f) {
    if (!f)
        return;
    f->eof = 0; /* rewind clears the end-of-file indicator (7.19.5.4) */
    f->err = 0;
    f->pushed = 0;
    if (f->kind == 1 || f->kind == 2)
        f->pos = 0;
    else if (f->kind == 3)
        f->len = 0;
}

FILE *open_memstream(char **bufp, size_t *sizep) {
    struct __b32_file *f = calloc(1, sizeof *f); /* zero, so no field is malloc garbage */
    if (!f)
        return NULL;
    f->kind = 3;
    f->buf = 0;
    f->len = f->cap = 0;
    f->eof = 0; /* as above */
    f->bufp = bufp;
    f->sizep = sizep;
    return f;
}

/* the scanf family (C99 7.19.6.2): one conversion routine behind fscanf,
 * scanf, sscanf and their v-forms; a floating field is strtod's text. */
static int is_space(char c) {
    return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\v' || c == '\f';
}
struct sin { /* the input: a FILE or a string, with one pushed-back character */
    FILE *f;
    const char *s;
    int push, pushed, got;
};
static int sin_get(struct sin *in) {
    /* got counts consumed characters, so a pushed-back character
 * counts again only when it is read back (for %n, 7.19.6.2p14) */
    if (in->pushed) { int c = in->push; in->pushed = 0; in->got++; return c; }
    if (in->f) { int c = fgetc(in->f); if (c != EOF) in->got++; return c; }
    if (!*in->s) return EOF;
    in->got++;
    return (unsigned char)*in->s++;
}
static void sin_put(struct sin *in, int c) {
    if (c != EOF && !in->pushed) { in->push = c; in->pushed = 1; in->got--; }
}
static int isdig(int c) { return c >= '0' && c <= '9'; }
static int hexval(int c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}
/* the magnitude of an integer field, base 0 for %i; 1: read, 0: matching
 * failure, -1: input failure; the field's last character is pushed back. */
static int scan_uint(struct sin *in, int base, int width, unsigned long long *val, int *neg) {
    unsigned long long u = 0;
    int c, sgn = 0, dig = 0, used = 0;
    while ((c = sin_get(in)) != EOF && is_space(c)) ;
    if (c == EOF) return -1;
    if (c == '+' || c == '-') { sgn = c == '-'; used++; c = sin_get(in); }
    if (c == '0' && (base == 0 || base == 16)) { /* the 0 / 0x prefix */
        int d = sin_get(in);
        /* the 0x prefix counts against the width, both characters, and is only
         * taken when it fits: with one character left the item is the plain 0, and a
         * prefix that fills the width leaves no digit, a matching failure (7.19.6.2p9) */
        if ((d == 'x' || d == 'X') && (width <= 0 || used + 1 < width)) {
            base = 16; used += 2; c = sin_get(in);
        }
        else { if (base == 0) base = 8; if (d != EOF) sin_put(in, d); }
    } else if (base == 0) base = 10;
    for (;;) {
        int v = hexval(c);
        if (v < 0 || v >= base || (width > 0 && used >= width)) { sin_put(in, c); break; }
        if (u > 0xFFFFFFFFFFFFFFFFULL / (unsigned)base) u = 0xFFFFFFFFFFFFFFFFULL;
        else u = u * (unsigned)base + (unsigned)v;
        dig = 1; used++;
        c = sin_get(in);
    }
    if (!dig) return 0;
    *val = u; *neg = sgn;
    return 1;
}
/* the text of a floating field (strtod's syntax) into a malloc'd buffer;
 * 1: read, 0: matching failure, -1: input failure. at most `width`
 * characters are collected -- the width counts the sign, the exponent and
 * the inf/nan letters too (7.19.6.2p10) -- and only a complete item is
 * accepted: an exponent without digits, a 0x without a hex digit or a
 * partial inf/nan word (7.19.6.2p10, 7.20.1.3p3) is a matching failure.
 * The character that ended the item is pushed back. */
static int scan_fp(struct sin *in, int width, char **bp) {
    char *b = malloc(24);
    size_t n = 0, cap = 24, w0 = 0;
    int c, hex = 0, hexd = 0, exp = 0, expd = 0, dig = 0;
#define FPADD(ch) do { \
        if (n + 1 >= cap) { cap *= 2; b = realloc(b, cap); } \
        b[n++] = (ch); } while (0)
#define FPFULL() (width <= 0 || n < (size_t)width)
    if (!b) return -1;
    while ((c = sin_get(in)) != EOF && is_space(c)) ;
    if (c == EOF) { free(b); return -1; }
    if (c == '+' || c == '-') { FPADD(c); c = sin_get(in); }
    if (c == 'i' || c == 'n' || c == 'I' || c == 'N') { /* inf, nan(...) (any
        spelling is buffered; the word must be complete within the width) */
        w0 = n;
        for (; c != EOF && FPFULL() && ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                        c == '(' || c == ')' || isdig(c)); c = sin_get(in))
            FPADD(c);
        sin_put(in, c);
        b[n] = 0;
        {   int ok = 0, depth = 0; size_t i;
            if (n - w0 >= 3) {
                char l0 = b[w0] | 32, l1 = b[w0 + 1] | 32, l2 = b[w0 + 2] | 32;
                if (l0 == 'i' && l1 == 'n' && l2 == 'f') ok = 1;
                else if (l0 == 'n' && l1 == 'a' && l2 == 'n') {
                    for (i = w0 + 3; i < n; i++) {
                        if (b[i] == '(') depth++;
                        else if (b[i] == ')' && --depth < 0) break;
                    }
                    ok = depth == 0;
                }
            }
            if (!ok) { free(b); return 0; }
        }
        *bp = b;
        return 1;
    }
    if (c == '0') {
        FPADD('0'); dig = 1; c = sin_get(in);
        if ((c == 'x' || c == 'X') && FPFULL()) { hex = 1; FPADD(c); c = sin_get(in); }
    }
    for (;;) {
        if (FPFULL() && (hex ? (hexval(c) >= 0 || c == '.') : (isdig(c) || c == '.'))) {
            if (hex) { if (hexval(c) >= 0) { dig = 1; hexd = 1; } }
            else if (isdig(c)) dig = 1;
            FPADD(c); c = sin_get(in);
            continue;
        }
        if ((hex ? (c == 'p' || c == 'P') : (c == 'e' || c == 'E')) && !exp) {
            if (!FPFULL()) { sin_put(in, c); break; }
            exp = 1; FPADD(c); c = sin_get(in);
            if ((c == '+' || c == '-') && FPFULL()) { FPADD(c); c = sin_get(in); }
            while (isdig(c) && FPFULL()) { expd = 1; FPADD(c); c = sin_get(in); }
            sin_put(in, c);
            break;
        }
        sin_put(in, c);
        break;
    }
    b[n] = 0;
    if (!dig || (hex && !hexd) || (exp && !expd)) { free(b); return 0; }
    *bp = b;
    return 1;
}
static int scan_core(FILE *f, const char *s, const char *fmt, va_list ap) {
    struct sin in = { f, s, 0, 0, 0 };
    int n = 0;
    for (; *fmt; fmt++) {
        int c = EOF; /* gcc can't prove the %[, %s loops run once */
        if (is_space(*fmt)) { /* a white-space directive matches any amount */
            while ((c = sin_get(&in)) != EOF && is_space(c)) ;
            /* EOF is returned only when input fails
             * before the first conversion, and a white-space directive is not
             * a conversion that can fail: at EOF the scan just goes on. */
            if (c != EOF)
                sin_put(&in, c);
            continue;
        }
        if (*fmt != '%') { /* an ordinary format character */
            c = sin_get(&in);
            if (c != (unsigned char)*fmt) {
                sin_put(&in, c);
                return c == EOF && !n ? EOF : n;
            }
            continue;
        }
        if (fmt[1] == '%') { /* %% matches a literal % */
            c = sin_get(&in);
            if (c != '%') {
                sin_put(&in, c);
                /* a failed %% with nothing
                 * assigned yet returns EOF when only white space and EOF
                 * are left in the input (sscanf(" ", "%%%d") is -1, not 0);
                 * a normal literal mismatch stays n. String inputs can be
                 * looked past the one pushed-back character. */
                if (!n && c != EOF && is_space(c) && !in.f) {
                    const char *p = in.s;
                    for (; *p && is_space((unsigned char)*p); p++) ;
                    if (!*p) return EOF;
                }
                return c == EOF && !n ? EOF : n;
            }
            fmt++;
            continue;
        }
        {
            int sup = 0, width = 0, lm = 0, conv, st, i;
            unsigned long long u = 0;
            long long v;
            int neg = 0;
            fmt++;
            if (*fmt == '*') { sup = 1; fmt++; }
            while (isdig(*fmt)) width = width * 10 + (*fmt++ - '0');
            for (;;) { /* the length modifiers */
                if (*fmt == 'h') { lm = lm == 2 ? 1 : 2; fmt++; }
                else if (*fmt == 'l') { lm = lm == 3 ? 4 : 3; fmt++; }
                else if (*fmt == 'j' || *fmt == 'z' || *fmt == 't' || *fmt == 'L') {
                    lm = *fmt == 'j' ? 5 : *fmt == 'z' ? 6 : *fmt == 't' ? 7 : 8;
                    fmt++;
                    break;
                } else break;
            }
            conv = *fmt;
            if (conv == 'E' || conv == 'F' || conv == 'G' || conv == 'A' || conv == 'X')
                conv += 32; /* the input forms are the lowercase ones */
            if (conv == 'n') {
                if (!sup) *va_arg(ap, int *) = in.got;
                continue;
            }
            if (conv == 'c') { /* no white-space skip, no NUL (7.19.6.2p15) */
                char *dst = sup ? 0 : va_arg(ap, char *); /* %*c takes no argument */
                int w = width ? width : 1;
                for (i = 0; i < w; i++) {
                    c = sin_get(&in);
                    if (c == EOF) break;
                    if (!sup) dst[i] = (char)c;
                }
                if (i < w) return n ? n : EOF; /* input failure partway in */
                if (!sup) n++;
                continue;
            }
            if (conv == 's') {
                char *dst = sup ? 0 : va_arg(ap, char *); /* %*s takes no argument */
                int w = width ? width : 0x7FFFFFFF;
                while ((c = sin_get(&in)) != EOF && is_space(c)) ;
                if (c == EOF) return n ? n : EOF;
                for (i = 0; i < w && !is_space(c); ) {
                    if (!sup) dst[i++] = (char)c;
                    if (i >= w) break; /* the field is full: no look-ahead */
                    c = sin_get(&in);
                    if (c == EOF) break;
                }
                if (i < w) sin_put(&in, c); /* the terminator goes back */
                if (!sup) { dst[i] = 0; n++; }
                continue;
            }
            if (conv == '[') {
                unsigned char keep[256];
                char *dst = sup ? 0 : va_arg(ap, char *); /* %*[ takes no argument */
                int negset = 0;
                fmt++; /* past the '[' */
                memset(keep, 0, sizeof keep);
                if (*fmt == '^') { negset = 1; fmt++; }
                if (*fmt == ']') { keep[(unsigned char)']'] = 1; fmt++; } /* a ] first is a member */
                for (; *fmt && *fmt != ']'; ) { /* members and a-b ranges (7.19.6.2p8) */
                    int lo = (unsigned char)*fmt, hi = lo;
                    if (fmt[1] == '-' && fmt[2] && fmt[2] != ']') { hi = (unsigned char)fmt[2]; fmt += 2; }
                    for (; lo <= hi; lo++) keep[lo] = 1;
                    fmt++;
                }
                if (!*fmt) return n; /* an unterminated list: the scan ends */
                for (i = 0; i < (width ? width : 0x7FFFFFFF); i++) {
                    c = sin_get(&in);
                    if (c == EOF || (keep[c] != 0) == negset) break;
                    if (!sup) dst[i] = (char)c;
                }
                /* only a character looked at
                 * beyond the field goes back; when the width is used up no
                 * character was read past it, so nothing is pushed back. */
                if (i < (width ? width : 0x7FFFFFFF))
                    sin_put(&in, c);
                if (!i) return c == EOF && !n ? EOF : n; /* EOF before any character */
                if (!sup) { dst[i] = 0; n++; }
                continue;
            }
            if (conv == 'd' || conv == 'i' || conv == 'o' || conv == 'u' || conv == 'x' ||
                conv == 'p') {
                int base = conv == 'd' || conv == 'u' ? 10 : conv == 'i' ? 0 : conv == 'o' ? 8 : 16;
                int sgnconv = conv == 'd' || conv == 'i';
                st = scan_uint(&in, base, width, &u, &neg);
                if (st < 0) return n ? n : EOF;
                if (!st) return n;
                if (conv == 'p') {
                    if (!sup) { *va_arg(ap, void **) = (void *)(size_t)u; n++; }
                    continue;
                }
                v = sgnconv && neg ? (u > 9223372036854775807ULL ? -9223372036854775807LL - 1
                                                                  : -(long long)u)
                                   : (long long)u;
                if (!sgnconv && neg)
                    u = 0ULL - u; /* %u %o %x convert as strtoul does (7.19.6.2p12) */
                if (!sup) {
                    switch (lm) {
                    case 1: if (sgnconv) *va_arg(ap, signed char *) = v; else *va_arg(ap, unsigned char *) = u; break;
                    case 2: if (sgnconv) *va_arg(ap, short *) = v; else *va_arg(ap, unsigned short *) = u; break;
                    case 3: if (sgnconv) *va_arg(ap, long *) = v; else *va_arg(ap, unsigned long *) = u; break;
                    case 4: case 5: if (sgnconv) *va_arg(ap, long long *) = v; else *va_arg(ap, unsigned long long *) = u; break;
                    case 6: *va_arg(ap, size_t *) = u; break;
                    case 7: *va_arg(ap, ptrdiff_t *) = v; break;
                    default: if (sgnconv) *va_arg(ap, int *) = v; else *va_arg(ap, unsigned int *) = u; break;
                    }
                    n++;
                }
                continue;
            }
            if (conv == 'a' || conv == 'e' || conv == 'f' || conv == 'g') {
                char *txt;
                st = scan_fp(&in, width, &txt);
                if (st < 0) return n ? n : EOF;
                if (!st) return n;
                if (!sup) {
                    double d = strtod(txt, 0);
                    if (lm == 3 || lm == 8) *va_arg(ap, double *) = d; /* %lf and %Lf */
                    else *va_arg(ap, float *) = (float)d;
                    n++;
                }
                free(txt);
                continue;
            }
            return n; /* an unknown conversion ends the scan */
        }
    }
    return n;
}
int vfscanf(FILE *f, const char *fmt, va_list ap) { return scan_core(f, 0, fmt, ap); }
int vsscanf(const char *s, const char *fmt, va_list ap) { return scan_core(0, s, fmt, ap); }
int vscanf(const char *fmt, va_list ap) { return vfscanf(stdin, fmt, ap); }
int fscanf(FILE *f, const char *fmt, ...) {
    va_list ap; int r;
    va_start(ap, fmt); r = vfscanf(f, fmt, ap); va_end(ap);
    return r;
}
int sscanf(const char *s, const char *fmt, ...) {
    va_list ap; int r;
    va_start(ap, fmt); r = vsscanf(s, fmt, ap); va_end(ap);
    return r;
}
int scanf(const char *fmt, ...) {
    va_list ap; int r;
    va_start(ap, fmt); r = vfscanf(stdin, fmt, ap); va_end(ap);
    return r;
}
void __b32_assert_fail(const char *expr, const char *file, int line) {
    fputs("Assertion failed: ", stdout);
    fputs(expr, stdout);
    fputs(", file ", stdout);
    fputs(file, stdout);
    fputs(", line ", stdout);
    print_int(line);
    putchar('\n');
    __b32_exit(134);
}
