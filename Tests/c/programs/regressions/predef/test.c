/* the predefined macros (pp.c's table) must agree with the headers they mirror and
 * with B32P4. The folder (own) form makes b32cc preprocess this with its own preprocessor. */
#include <limits.h>
#include <stddef.h>
#include <stdint.h>
#if __CHAR_BIT__ != 8
#error CHAR_BIT
#endif
#if __INT_MAX__ != INT_MAX
#error INT_MAX
#endif
#if __LONG_MAX__ != LONG_MAX
#error LONG_MAX
#endif
/* int, long long, float and double are the same size on any C99 host; long and the
 * pointer are not (a 64-bit host has 8), so those two are checked against the real
 * sizeof() in main() below — the macros must agree with the types they name. */
#if __SIZEOF_INT__ != 4
#error size of int
#endif
#if __SIZEOF_LONG_LONG__ != 8
#error size of long long
#endif
#if __SIZEOF_FLOAT__ != 4 || __SIZEOF_DOUBLE__ != 8
#error size of float or double
#endif
int main(void) {
    __SIZE_TYPE__ s = (size_t)1;
    __PTRDIFF_TYPE__ pd = 0;
    __INTPTR_TYPE__ ip = 0;
    __UINTPTR_TYPE__ up = 0;
    __INTMAX_TYPE__ im = 0;
    __UINTMAX_TYPE__ um = 0;
    __INT8_TYPE__ i8 = 0;
    __INT16_TYPE__ i16 = 0;
    __INT32_TYPE__ i32 = 0;
    __INT64_TYPE__ i64 = 0;
    __UINT8_TYPE__ u8 = 0;
    __UINT16_TYPE__ u16 = 0;
    __UINT32_TYPE__ u32 = 0;
    __UINT64_TYPE__ u64 = 0;
    __INT_LEAST8_TYPE__ il8 = 0;
    __INT_LEAST32_TYPE__ il32 = 0;
    __UINT_LEAST8_TYPE__ ul8 = 0;
    __UINT_LEAST32_TYPE__ ul32 = 0;
    __INT_FAST16_TYPE__ if16 = 0;
    __UINT_FAST32_TYPE__ uf32 = 0;
    if (sizeof(__SIZE_TYPE__) != sizeof(size_t)) return 1;
    if (sizeof(__INT32_TYPE__) != sizeof(int32_t)) return 2;
    if (sizeof(__INT_LEAST8_TYPE__) != sizeof(int8_t)) return 3;
    if (sizeof(__UINT_LEAST32_TYPE__) != sizeof(uint32_t)) return 4;
    if (sizeof(__INTPTR_TYPE__) != sizeof(void *)) return 5;
    if (sizeof(__INT64_TYPE__) != sizeof(int64_t)) return 6;
    if (__SIZEOF_LONG__ != sizeof(long)) return 7;
    if (__SIZEOF_POINTER__ != sizeof(void *)) return 8;
    return (int)(s + pd + ip + up + im + um + i8 + i16 + i32 + i64 + u8 + u16 + u32 + u64
                 + il8 + il32 + ul8 + ul32 + if16 + uf32 - 1);
}