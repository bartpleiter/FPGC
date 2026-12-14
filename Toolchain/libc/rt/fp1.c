/* fp1: the double-precision floating point in software, a member of librt.a. */
unsigned long long __b32_dneg(unsigned long long a) { return a ^ (1ULL << 63); }
int __b32_dnan(unsigned long long a) { return (a >> 52 & 0x7FF) == 0x7FF && (a & 0xFFFFFFFFFFFFFULL) != 0; }
unsigned long long __b32_dabs0(unsigned long long a) { return a & 0x7FFFFFFFFFFFFFFFULL; }
/* a and b are added exactly, then rounded once to nearest-even.
   Significands are normalized so value = m * 2^(e-1075), 2^52 <= m < 2^53.
   Subnormal results round onto the subnormal grid with the original
   guard and sticky bits, so no double rounding can occur. */
