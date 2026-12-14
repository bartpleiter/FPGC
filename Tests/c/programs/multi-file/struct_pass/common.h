#ifndef COMMON_H
#define COMMON_H
int putchar(int c);
struct Vec { int x, y; char tag; };
struct Vec mk(int x, int y);
struct Vec add(struct Vec a, struct Vec b);
#endif
