#ifndef __B32_LIBC_STDIO_H
#define __B32_LIBC_STDIO_H
#include <stddef.h>
#define EOF (-1)
typedef struct __b32_file FILE;
extern FILE *stdin;
extern FILE *stdout;
extern FILE *stderr;
int putchar(int c);
int puts(const char *s);
int fputc(int c, FILE *f);
int putc(int c, FILE *f);
int fputs(const char *s, FILE *f);
void b32_wr_n(const char *s, size_t n, FILE *f);
int fflush(FILE *f);
#define SEEK_SET 0
#define SEEK_CUR 1
#define SEEK_END 2
FILE *fopen(const char *path, const char *mode);
int fclose(FILE *f);
FILE *freopen(const char *path, const char *mode, FILE *f);
size_t fread(void *p, size_t s, size_t n, FILE *f);
size_t fwrite(const void *p, size_t s, size_t n, FILE *f);
int fseek(FILE *f, long off, int whence);
long ftell(FILE *f);
typedef long fpos_t; /* C99 7.19.9.4; a long holds the whole position here */
int fgetpos(FILE *f, fpos_t *pos);
int fsetpos(FILE *f, const fpos_t *pos);
void rewind(FILE *f);
int getchar(void);
int ungetc(int c, FILE *f);
int ferror(FILE *f);
void perror(const char *s);
int fgetc(FILE *f);
int getc(FILE *f);
int printf(const char *fmt, ...);
int fprintf(FILE *f, const char *fmt, ...);
int sprintf(char *buf, const char *fmt, ...);
int snprintf(char *buf, size_t n, const char *fmt, ...);
int vprintf(const char *fmt, __builtin_va_list ap);
int vfprintf(FILE *f, const char *fmt, __builtin_va_list ap);
int vsprintf(char *buf, const char *fmt, __builtin_va_list ap);
int vsnprintf(char *buf, size_t n, const char *fmt, __builtin_va_list ap);
int sscanf(const char *s, const char *fmt, ...);
int scanf(const char *fmt, ...);
int vscanf(const char *fmt, __builtin_va_list ap);
int fscanf(FILE *f, const char *fmt, ...);
int vfscanf(FILE *f, const char *fmt, __builtin_va_list ap);
int vsscanf(const char *s, const char *fmt, __builtin_va_list ap);
FILE *open_memstream(char **bufp, size_t *sizep);
int remove(const char *path); /* for Doom */
int rename(const char *from, const char *to); /* for Doom */
#define BUFSIZ 1024
#define _IOFBF 0
#define _IOLBF 1
#define _IONBF 2
#define L_tmpnam 32
/* the limits tests use as array bounds (C99 7.19.3, as glibc has them) */
#define FOPEN_MAX 16
#define FILENAME_MAX 4096
#define TMP_MAX 23832
char *fgets(char *s, int n, FILE *f);
int feof(FILE *f);
void clearerr(FILE *f);
int setvbuf(FILE *f, char *buf, int mode, size_t n);
FILE *tmpfile(void);
char *tmpnam(char *s);
#endif
