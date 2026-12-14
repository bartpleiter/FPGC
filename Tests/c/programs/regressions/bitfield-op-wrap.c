/* an operation on a bit-field is reduced to the field width (pr32244-1,
   bitfld-3): a shift wraps at the left field's width, other operations at
   the widest operand's */
struct A { unsigned long long b:40; };
struct B { unsigned long long u33:33; unsigned long long u41:41; };
struct A x = {0x0100};
struct B y = {0x100000, 0x100000};
int main(void) {
    if (x.b << 32 != 0) return 1;
    if (x.b << 31 != 0x80000000ULL) return 2;
    if (y.u33 * y.u33 != 0) return 3;
    if (y.u33 * y.u41 != 0x10000000000ULL) return 4;
    if (y.u33 + 1 == 0) return 5; /* a plain int operand keeps 33 bits */
    return 0;
}