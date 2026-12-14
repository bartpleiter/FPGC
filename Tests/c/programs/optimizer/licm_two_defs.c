/* a ternary's two arms define one vreg (the IR is not strict SSA there); licm may move such a def only if it is the vreg's only one. */
int putchar(int c);
unsigned int la[8];
int main(void) {
    unsigned long x = 50, y = 91;
    int i2 = 0;
    do {
        i2++;
        x += ((2147483647L == la[3]) * x) ? ((y + y), 2147483647) : ((x ^ 7) << ((y & 1) & 31));
    } while (i2 < 2);
    putchar('0' + (int)(x & 15));
    putchar('\n');
    return 0;
}
