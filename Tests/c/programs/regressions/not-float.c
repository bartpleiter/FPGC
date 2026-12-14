/* ! on a float compares with zero in double, not on the bit pattern
 * (torture 20080529-1: !!c * 7LL == 0 made b32cc read a vreg of -1) */
int test(float c) { return !!c * 7LL == 0; }
int main(void) {
    if (test(1.0f) != 0) return 1;
    if (test(0.0f) != 1) return 2;
    if (test(-0.0f) != 1) return 3;
    return 0;
}
