// error: invalid operands
int f(int *p, double d) {
    int r = 1.0 + p;
    return r;
}
