/* a K&R declaration list may start with struct/union/enum (torture
 * 921112-1: "union u *x, v;" gave "expected ';' or '{'") */
union u {
    struct { int i1, i2; } t;
    double d;
} v;

int f(x, v2)
    union u *x, v2;
{
    *x = v2;
    return 0;
}

int main(void) {
    union u arr[2];
    union u s;
    s.t.i1 = 1;
    s.t.i2 = 2;
    v = s;
    if (f(&arr[1], v)) return 1;
    if (arr[1].t.i1 != 1 || arr[1].t.i2 != 2) return 2;
    arr[0].d = 1.5;
    if (arr[0].d != 1.5) return 3;
    return 0;
}
