/* 991014-1: a struct's sizeof needs more than 31 bits of bit-position math
   (an array near 2 GB): the layout counters must not overflow int */
struct S {
    short buf[(1L << 30) - 256];
    int a;
    int b;
    int c;
    int d;
};
int main(void) {
    unsigned long n = sizeof(short) * ((1L << 30) - 256);
    if (sizeof(struct S) != n + 4 * sizeof(int)) return 1;
    if ((unsigned long)(&((struct S *)0)->a) != n) return 2;
    if (sizeof(struct S) != 2147483152UL) return 3;
    return 0;
}