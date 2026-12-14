/* a signed 64-bit bit-field with an offset: the read shifts the field
   down with 64 - W, not 64 - (bit_offset + W) (991118-1, bf64-1's shape) */
struct T { long long int pad:12; long long int field:52; };
struct U { long long int field:53; long long int pad:11; };
int main(void) {
    struct T t; t.pad = 10; t.field = 4000000000000LL;
    if (t.field != 4000000000000LL) return 1;
    if (t.pad != 10) return 2;
    t.field = -1LL >> 11; /* all 52 bits set, sign-extended on read */
    if (t.field != (1LL << 51) - 1) return 3;
    struct U u; u.field = 8000000000000LL; u.pad = -48; /* 11 bits fit -1024..1023 */
    if (u.field != 8000000000000LL) return 4;
    if (u.pad != -48) return 5;
    return 0;
}