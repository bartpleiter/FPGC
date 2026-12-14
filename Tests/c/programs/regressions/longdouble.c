/* long double (C99 6.2.5p10, 7.1.2.4): b32p4 gives it double's size, alignment and
 * format, but it is its own type. Values are exact in both formats (gcc -m32's long double
 * is wider but exact on these), so both compilers must return the same code. */
static long double add(long double a, long double b) { return a + b; }
int main(void) {
    long double x = 1.5L;
    long double y = 2.25L;
    long double *p;
    long double arr[2];
    double d;
    if (add(x, y) != 3.75L) return 2;
    d = x;
    if (d != 1.5) return 3;
    if ((long double)d != 1.5L) return 4;
    arr[0] = 0.5L;
    arr[1] = add(arr[0], x);
    if (arr[1] != 2.0L) return 5;
    p = &arr[0];
    *p = 4.0L;
    if (arr[0] != 4.0L) return 6;
    return 0;
}