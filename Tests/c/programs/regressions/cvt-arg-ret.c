/* arguments convert to the parameter's type and a return to the
   function's type (C99 6.5.2.2, 6.9.1p3); cvt-1's shape */
long g2(double f) { return f; }
double f(long i) { return g2(i); }
long h(double x) { return x; }
int main(void) {
    if (f(123456789L) != 123456789.0) return 1;
    if (h(42.0) != 42) return 2;
    return 0;
}