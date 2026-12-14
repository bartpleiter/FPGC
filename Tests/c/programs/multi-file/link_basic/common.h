#ifndef COMMON_H
#define COMMON_H
int putchar(int c);
void pr(int v);
extern int counter;
extern int table[];
struct Acc { int sum, n; };
void acc_add(struct Acc *a, int v);
int acc_mean(struct Acc a);
const char *greeting(void);
#endif
