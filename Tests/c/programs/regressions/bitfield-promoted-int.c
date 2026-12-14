/* a 64-bit-unit field whose value fits the promoted class is read and
   operated on as int (bf-sign-2): (field - 2) wraps as int, not to the
   field width, and the wide load feeding the operation must not corrupt
   the IR */
struct X {
    unsigned int u3:3;
    signed long int s31:31;
    signed long int s32:32;
    unsigned long int u31:31;
    unsigned long int u32:32;
    unsigned long long ull3:3;
    unsigned long long ull35:35;
    unsigned u15:15;
};
struct X x;
int main(void) {
    x.ull3 = 0;
    if ((x.ull3 - 2) >= 0) return 1;
    if (!(x.ull3 - 2 < 0)) return 2;
    x.ull3 = 7;
    if ((x.ull3 - 2) < 0) return 3;
    if ((x.ull3 - 2) >= 0) return 4; /* 5 as int */
    x.ull3 = 1;
    if ((x.ull3 * x.ull3) < 0) return 5;
    return 0;
}