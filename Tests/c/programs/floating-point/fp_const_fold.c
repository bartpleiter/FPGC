/* Floating constant expressions folded by the compiler, against the same operations at run time.
   C99 6.6 and F.7.4: a constant expression is evaluated as at run time,
   rounded once per operation (FLT_EVAL_METHOD 0), so both columns and the host agree bit for bit. */
#include <stdio.h>
#include <string.h>

static void show(const char *name, double d) {
    unsigned long long u;
    memcpy(&u, &d, sizeof u);
    printf("%s %08x%08x\n", name, (unsigned)(u >> 32), (unsigned)u);
}

static void showf(const char *name, float f) {
    unsigned u;
    memcpy(&u, &f, sizeof u);
    printf("%s %08x\n", name, u);
}

#define EXPRS(X) \
    X(add, 0.1 + 0.2) X(sub, 0.3 - 0.1) X(subtiny, 1.0 - 1e-17) X(mul, 0.1 * 3) X(div, 1.0 / 3) \
    X(neg, -0.5) X(negz, -0.0) X(zsum, -0.0 + 0.0) X(big, 1e308 * 10) X(sub_n, 4.9e-324 / 2) \
    X(tiny, 2.2250738585072014e-308 / 3) X(ip, 3 + 0.5) X(ll, (double)9007199254740993LL) \
    X(ull, (double)18446744073709551615ULL) X(cast_i, (double)(int)2.9) X(cast_neg, (double)(int)-2.9) \
    X(cmp, (double)(0.1 + 0.2 == 0.3)) X(cmp2, (double)(1.0 < 2.0)) X(cond, 1.5 > 1 ? 0.25 : 0.75) \
    X(hex, 0x1.8p3 * 0.5) X(nan_ne, (double)(0.0 / 0.0 != 0.0 / 0.0)) X(inf, 1.0 / 0.0) \
    X(ninf, -1.0 / 0.0) X(chain, 0.1 + 0.2 + 0.3 + 0.4) X(mix, 1e16 + 1.0 - 1e16)

#define FEXPRS(X) \
    X(f_add, 0.1f + 0.2f) X(f_mul, 0.1f * 3.0f) X(f_div, 1.0f / 3.0f) X(f_narrow, (float)0.1) \
    X(f_round, (float)1.00000005960464477539) X(f_mix, 0.1f + 0.2) X(f_int, (float)16777217) \
    X(f_sub, (float)1e-46) X(f_big, (float)1e39)

#define STATIC(n, e) static const double s_##n = e;
#define STATICF(n, e) static const float s_##n = e;
EXPRS(STATIC)
FEXPRS(STATICF)
static const double table[] = { 0.1 + 0.2, 1.0 / 3, -0.0, 2.5 * 4 };
static const float ftable[] = { 0.1f + 0.2f, 1.0f / 3, (float)(0.1 + 0.2) };

int main(void) {
    volatile double one = 1.0;
    volatile float onef = 1.0f;
    int i;
#define PRINT(n, e) show("static " #n, s_##n); show("auto " #n, e); show("run " #n, (e) * one);
#define PRINTF(n, e) showf("static " #n, s_##n); showf("auto " #n, e); showf("run " #n, (e) * onef);
    EXPRS(PRINT)
    FEXPRS(PRINTF)
    for (i = 0; i < 4; i++)
        show("table", table[i]);
    for (i = 0; i < 3; i++)
        showf("ftable", ftable[i]);
    return 0;
}
