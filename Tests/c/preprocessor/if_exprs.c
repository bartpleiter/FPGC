#define FOO
#define SQ(x) ((x) * (x))
#define TEN 10
#if 1 + 2 * 3 == 7
int yes_0;
#else
int no_0;
#endif
#if -1 > 0u
int yes_1;
#else
int no_1;
#endif
#if -1 < 0
int yes_2;
#else
int no_2;
#endif
#if 0xFFFFFFFFFFFFFFFF == -1
int yes_3;
#else
int no_3;
#endif
#if (2 || 1 / 0)
int yes_4;
#else
int no_4;
#endif
#if 0 && (1 / 0)
int yes_5;
#else
int no_5;
#endif
#if 1 ? 2 : (1 / 0)
int yes_6;
#else
int no_6;
#endif
#if 'a' == 97
int yes_7;
#else
int no_7;
#endif
#if '\377' < 0
int yes_8;
#else
int no_8;
#endif
#if '\n' == 10
int yes_9;
#else
int no_9;
#endif
#if defined(FOO) && !defined BAR
int yes_10;
#else
int no_10;
#endif
#if defined FOO + defined(FOO) == 2
int yes_11;
#else
int no_11;
#endif
#if UNDEFINED_NAME == 0
int yes_12;
#else
int no_12;
#endif
#if int + 1 == 1
int yes_13;
#else
int no_13;
#endif
#if ~0 == -1
int yes_14;
#else
int no_14;
#endif
#if ~0u == 0xFFFFFFFFFFFFFFFF
int yes_15;
#else
int no_15;
#endif
#if (1 << 40) > 0
int yes_16;
#else
int no_16;
#endif
#if -9223372036854775807 - 1 < 0
int yes_17;
#else
int no_17;
#endif
#if 10 / 3 == 3 && -7 / 2 == -3 && -7 % 2 == -1
int yes_18;
#else
int no_18;
#endif
#if (0 ? 1u : -1) > 0
int yes_19;
#else
int no_19;
#endif
#if SQ(3) == 9
int yes_20;
#else
int no_20;
#endif
#if SQ(SQ(2)) == 16
int yes_21;
#else
int no_21;
#endif
#if -1 >> 63 == -1
int yes_22;
#else
int no_22;
#endif
#if (3 > 2) + (2 > 3) == 1
int yes_23;
#else
int no_23;
#endif
#if 0x10 == 16 && 010 == 8 && 10u == 10
int yes_24;
#else
int no_24;
#endif
#if !0 == 1 && !5 == 0
int yes_25;
#else
int no_25;
#endif
#if (1 ^ 3) == 2 && (6 & 3) == 2 && (4 | 1) == 5
int yes_26;
#else
int no_26;
#endif
#if 2 - 3 < 0
int yes_27;
#else
int no_27;
#endif
#if 2u - 3 > 0
int yes_28;
#else
int no_28;
#endif
#if 1ULL << 63 > 0
int yes_30;
#else
int no_30;
#endif
#if TEN * TEN == 100
int yes_31;
#else
int no_31;
#endif
#if -2147483648 < 0
int yes_32;
#else
int no_32;
#endif
#if 4294967295 == 0xFFFFFFFF
int yes_33;
#else
int no_33;
#endif
#if (5 % 3 ? 7 : 8) == 7
int yes_34;
#else
int no_34;
#endif
#if 1 < 2 < 3
int yes_35;
#else
int no_35;
#endif
#if 0 || 0 || 3
int yes_36;
#else
int no_36;
#endif
#if defined(SQ)
int yes_37;
#else
int no_37;
#endif
#if 0
#if 1 / 0
#endif
#elif 1
int elif_taken;
#elif 1 / 0
#else
#endif
#if 1
int first;
#elif 1 / 0
#elif garbage +
#endif
#ifdef FOO
#if 0
#elif defined FOO
int nested_elif;
#endif
#endif
