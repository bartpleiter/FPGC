int putchar(int c);
void pr(int v) { unsigned u = v < 0 ? -(unsigned)v : (unsigned)v; char b[12]; int n = 0; if (v < 0) putchar(45); do { b[n++] = 48 + u % 10; u /= 10; } while (u); while (n) putchar(b[--n]); putchar(10); }
struct S0 { long b0:26; short b1:15; signed int b2:13; unsigned short b3:6; unsigned b4:9; int b5:22; };
union B0 { struct S0 s; unsigned char b[sizeof(struct S0)]; };
void t0(void) {
    union B0 u; int i;
    for (i = 0; i < (int)sizeof u.b; i++) u.b[i] = 0;
    u.s.b0 = -1;
    u.s.b1 = 1;
    u.s.b2 = -1;
    u.s.b3 = 437;
    u.s.b4 = -1;
    u.s.b5 = -1;
    pr(sizeof u.s); for (i = 0; i < (int)sizeof u.b; i++) pr(u.b[i]);
    pr(u.s.b0);
    pr(u.s.b1);
    pr(u.s.b2);
    pr(u.s.b3);
    pr(u.s.b4);
    pr(u.s.b5);
}
union S1 { _Bool b0:1; unsigned short b1:13; };
union B1 { union S1 s; unsigned char b[sizeof(union S1)]; };
void t1(void) {
    union B1 u; int i;
    for (i = 0; i < (int)sizeof u.b; i++) u.b[i] = 0;
    u.s.b0 = 0;
    pr(sizeof u.s); for (i = 0; i < (int)sizeof u.b; i++) pr(u.b[i]);
    pr(u.s.b0);
}
struct S2 { unsigned char n0; unsigned b1:9; long :29; };
union B2 { struct S2 s; unsigned char b[sizeof(struct S2)]; };
void t2(void) {
    union B2 u; int i;
    for (i = 0; i < (int)sizeof u.b; i++) u.b[i] = 0;
    u.s.n0 = -1;
    u.s.b1 = -1;
    pr(sizeof u.s); for (i = 0; i < (int)sizeof u.b; i++) pr(u.b[i]);
    pr(u.s.n0);
    pr(u.s.b1);
}
union S3 { unsigned b0:22; signed char b1:3; };
union B3 { union S3 s; unsigned char b[sizeof(union S3)]; };
void t3(void) {
    union B3 u; int i;
    for (i = 0; i < (int)sizeof u.b; i++) u.b[i] = 0;
    u.s.b0 = 493;
    pr(sizeof u.s); for (i = 0; i < (int)sizeof u.b; i++) pr(u.b[i]);
    pr(u.s.b0);
}
struct S4 { signed char b0:4; unsigned char b1:4; unsigned n2; signed char b3:2; };
union B4 { struct S4 s; unsigned char b[sizeof(struct S4)]; };
void t4(void) {
    union B4 u; int i;
    for (i = 0; i < (int)sizeof u.b; i++) u.b[i] = 0;
    u.s.b0 = 1;
    u.s.b1 = 592;
    u.s.n2 = -1;
    u.s.b3 = -1;
    pr(sizeof u.s); for (i = 0; i < (int)sizeof u.b; i++) pr(u.b[i]);
    pr(u.s.b0);
    pr(u.s.b1);
    pr(u.s.n2);
    pr(u.s.b3);
}
struct S5 { unsigned long :5; unsigned char n1; };
union B5 { struct S5 s; unsigned char b[sizeof(struct S5)]; };
void t5(void) {
    union B5 u; int i;
    for (i = 0; i < (int)sizeof u.b; i++) u.b[i] = 0;
    u.s.n1 = -87;
    pr(sizeof u.s); for (i = 0; i < (int)sizeof u.b; i++) pr(u.b[i]);
    pr(u.s.n1);
}
union S6 { long b0:1; };
union B6 { union S6 s; unsigned char b[sizeof(union S6)]; };
void t6(void) {
    union B6 u; int i;
    for (i = 0; i < (int)sizeof u.b; i++) u.b[i] = 0;
    u.s.b0 = 1;
    pr(sizeof u.s); for (i = 0; i < (int)sizeof u.b; i++) pr(u.b[i]);
    pr(u.s.b0);
}
union S7 { _Bool n0; char b1:3; unsigned long n2; };
union B7 { union S7 s; unsigned char b[sizeof(union S7)]; };
void t7(void) {
    union B7 u; int i;
    for (i = 0; i < (int)sizeof u.b; i++) u.b[i] = 0;
    u.s.n0 = 1;
    pr(sizeof u.s); for (i = 0; i < (int)sizeof u.b; i++) pr(u.b[i]);
    pr(u.s.n0);
}
struct S8 { unsigned b0:13; unsigned :8; unsigned char b2:3; unsigned short :0; char :0; signed char b5:6; };
union B8 { struct S8 s; unsigned char b[sizeof(struct S8)]; };
void t8(void) {
    union B8 u; int i;
    for (i = 0; i < (int)sizeof u.b; i++) u.b[i] = 0;
    u.s.b0 = 219;
    u.s.b2 = 7;
    u.s.b5 = 46;
    pr(sizeof u.s); for (i = 0; i < (int)sizeof u.b; i++) pr(u.b[i]);
    pr(u.s.b0);
    pr(u.s.b2);
    pr(u.s.b5);
}
struct S9 { short b0:5; char b1:6; unsigned char n2; unsigned short b3:8; unsigned short :13; };
union B9 { struct S9 s; unsigned char b[sizeof(struct S9)]; };
void t9(void) {
    union B9 u; int i;
    for (i = 0; i < (int)sizeof u.b; i++) u.b[i] = 0;
    u.s.b0 = 9;
    u.s.b1 = 1;
    u.s.n2 = -1;
    u.s.b3 = 55;
    pr(sizeof u.s); for (i = 0; i < (int)sizeof u.b; i++) pr(u.b[i]);
    pr(u.s.b0);
    pr(u.s.b1);
    pr(u.s.n2);
    pr(u.s.b3);
}
struct S10 { short n0; unsigned short b1:4; long n2; char b3:4; unsigned char :0; signed int n5; int b6:26; };
union B10 { struct S10 s; unsigned char b[sizeof(struct S10)]; };
void t10(void) {
    union B10 u; int i;
    for (i = 0; i < (int)sizeof u.b; i++) u.b[i] = 0;
    u.s.n0 = 41;
    u.s.b1 = 1;
    u.s.n2 = 458918445;
    u.s.b3 = 1;
    u.s.n5 = -1;
    u.s.b6 = 1;
    pr(sizeof u.s); for (i = 0; i < (int)sizeof u.b; i++) pr(u.b[i]);
    pr(u.s.n0);
    pr(u.s.b1);
    pr(u.s.n2);
    pr(u.s.b3);
    pr(u.s.n5);
    pr(u.s.b6);
}
struct S11 { unsigned :18; unsigned long b1:29; _Bool n2; unsigned long n3; int b4:20; signed int b5:8; signed int n6; };
union B11 { struct S11 s; unsigned char b[sizeof(struct S11)]; };
void t11(void) {
    union B11 u; int i;
    for (i = 0; i < (int)sizeof u.b; i++) u.b[i] = 0;
    u.s.b1 = -1;
    u.s.n2 = 0;
    u.s.n3 = 1;
    u.s.b4 = 611;
    u.s.b5 = -1;
    u.s.n6 = 1;
    pr(sizeof u.s); for (i = 0; i < (int)sizeof u.b; i++) pr(u.b[i]);
    pr(u.s.b1);
    pr(u.s.n2);
    pr(u.s.n3);
    pr(u.s.b4);
    pr(u.s.b5);
    pr(u.s.n6);
}
union S12 { char b0:4; unsigned long :12; int n2; unsigned b3:4; char b4:2; long b5:6; long n6; };
union B12 { union S12 s; unsigned char b[sizeof(union S12)]; };
void t12(void) {
    union B12 u; int i;
    for (i = 0; i < (int)sizeof u.b; i++) u.b[i] = 0;
    u.s.b0 = -1;
    pr(sizeof u.s); for (i = 0; i < (int)sizeof u.b; i++) pr(u.b[i]);
    pr(u.s.b0);
}
struct S13 { int b0:8; unsigned short b1:10; signed char n2; short b3:8; short n4; signed int n5; int b6:12; };
union B13 { struct S13 s; unsigned char b[sizeof(struct S13)]; };
void t13(void) {
    union B13 u; int i;
    for (i = 0; i < (int)sizeof u.b; i++) u.b[i] = 0;
    u.s.b0 = -1;
    u.s.b1 = 11;
    u.s.n2 = -92;
    u.s.b3 = 1;
    u.s.n4 = -26;
    u.s.n5 = 908;
    u.s.b6 = 1;
    pr(sizeof u.s); for (i = 0; i < (int)sizeof u.b; i++) pr(u.b[i]);
    pr(u.s.b0);
    pr(u.s.b1);
    pr(u.s.n2);
    pr(u.s.b3);
    pr(u.s.n4);
    pr(u.s.n5);
    pr(u.s.b6);
}
union S14 { unsigned b0:32; unsigned char n1; signed int n2; unsigned char b3:5; unsigned char b4:6; unsigned long b5:5; };
union B14 { union S14 s; unsigned char b[sizeof(union S14)]; };
void t14(void) {
    union B14 u; int i;
    for (i = 0; i < (int)sizeof u.b; i++) u.b[i] = 0;
    u.s.b0 = -1;
    pr(sizeof u.s); for (i = 0; i < (int)sizeof u.b; i++) pr(u.b[i]);
    pr(u.s.b0);
}
struct S15 { signed char b0:5; unsigned long b1:18; unsigned long n2; signed int b3:15; unsigned short n4; _Bool n5; };
union B15 { struct S15 s; unsigned char b[sizeof(struct S15)]; };
void t15(void) {
    union B15 u; int i;
    for (i = 0; i < (int)sizeof u.b; i++) u.b[i] = 0;
    u.s.b0 = 1;
    u.s.b1 = 1;
    u.s.n2 = 1;
    u.s.b3 = -1;
    u.s.n4 = 826;
    u.s.n5 = 1;
    pr(sizeof u.s); for (i = 0; i < (int)sizeof u.b; i++) pr(u.b[i]);
    pr(u.s.b0);
    pr(u.s.b1);
    pr(u.s.n2);
    pr(u.s.b3);
    pr(u.s.n4);
    pr(u.s.n5);
}
struct S16 { _Bool :0; unsigned char b1:7; int b2:7; long :0; };
union B16 { struct S16 s; unsigned char b[sizeof(struct S16)]; };
void t16(void) {
    union B16 u; int i;
    for (i = 0; i < (int)sizeof u.b; i++) u.b[i] = 0;
    u.s.b1 = 732;
    u.s.b2 = -25;
    pr(sizeof u.s); for (i = 0; i < (int)sizeof u.b; i++) pr(u.b[i]);
    pr(u.s.b1);
    pr(u.s.b2);
}
struct S17 { int b0:25; signed char b1:7; unsigned long :4; char b3:8; char b4:7; unsigned b5:17; };
union B17 { struct S17 s; unsigned char b[sizeof(struct S17)]; };
void t17(void) {
    union B17 u; int i;
    for (i = 0; i < (int)sizeof u.b; i++) u.b[i] = 0;
    u.s.b0 = 1;
    u.s.b1 = -1;
    u.s.b3 = -1;
    u.s.b4 = -32;
    u.s.b5 = 10411;
    pr(sizeof u.s); for (i = 0; i < (int)sizeof u.b; i++) pr(u.b[i]);
    pr(u.s.b0);
    pr(u.s.b1);
    pr(u.s.b3);
    pr(u.s.b4);
    pr(u.s.b5);
}
struct S18 { signed char b0:4; unsigned char :0; };
union B18 { struct S18 s; unsigned char b[sizeof(struct S18)]; };
void t18(void) {
    union B18 u; int i;
    for (i = 0; i < (int)sizeof u.b; i++) u.b[i] = 0;
    u.s.b0 = 1;
    pr(sizeof u.s); for (i = 0; i < (int)sizeof u.b; i++) pr(u.b[i]);
    pr(u.s.b0);
}
union S19 { signed int n0; unsigned short n1; _Bool b2:1; };
union B19 { union S19 s; unsigned char b[sizeof(union S19)]; };
void t19(void) {
    union B19 u; int i;
    for (i = 0; i < (int)sizeof u.b; i++) u.b[i] = 0;
    u.s.n0 = -30989613;
    pr(sizeof u.s); for (i = 0; i < (int)sizeof u.b; i++) pr(u.b[i]);
    pr(u.s.n0);
}
struct S20 { unsigned short n0; _Bool :0; };
union B20 { struct S20 s; unsigned char b[sizeof(struct S20)]; };
void t20(void) {
    union B20 u; int i;
    for (i = 0; i < (int)sizeof u.b; i++) u.b[i] = 0;
    u.s.n0 = 30611;
    pr(sizeof u.s); for (i = 0; i < (int)sizeof u.b; i++) pr(u.b[i]);
    pr(u.s.n0);
}
union S21 { char b0:1; char n1; char b2:2; };
union B21 { union S21 s; unsigned char b[sizeof(union S21)]; };
void t21(void) {
    union B21 u; int i;
    for (i = 0; i < (int)sizeof u.b; i++) u.b[i] = 0;
    u.s.b0 = -1;
    pr(sizeof u.s); for (i = 0; i < (int)sizeof u.b; i++) pr(u.b[i]);
    pr(u.s.b0);
}
struct S22 { int b0:5; int b1:24; unsigned long b2:9; signed char n3; _Bool :0; short b5:7; int b6:10; };
union B22 { struct S22 s; unsigned char b[sizeof(struct S22)]; };
void t22(void) {
    union B22 u; int i;
    for (i = 0; i < (int)sizeof u.b; i++) u.b[i] = 0;
    u.s.b0 = 24;
    u.s.b1 = 1;
    u.s.b2 = -211;
    u.s.n3 = 26;
    u.s.b5 = -1;
    u.s.b6 = -1;
    pr(sizeof u.s); for (i = 0; i < (int)sizeof u.b; i++) pr(u.b[i]);
    pr(u.s.b0);
    pr(u.s.b1);
    pr(u.s.b2);
    pr(u.s.n3);
    pr(u.s.b5);
    pr(u.s.b6);
}
struct S23 { long b0:29; };
union B23 { struct S23 s; unsigned char b[sizeof(struct S23)]; };
void t23(void) {
    union B23 u; int i;
    for (i = 0; i < (int)sizeof u.b; i++) u.b[i] = 0;
    u.s.b0 = 752;
    pr(sizeof u.s); for (i = 0; i < (int)sizeof u.b; i++) pr(u.b[i]);
    pr(u.s.b0);
}
struct S24 { unsigned short b0:10; signed int n1; unsigned char b2:6; unsigned b3:23; };
union B24 { struct S24 s; unsigned char b[sizeof(struct S24)]; };
void t24(void) {
    union B24 u; int i;
    for (i = 0; i < (int)sizeof u.b; i++) u.b[i] = 0;
    u.s.b0 = 1;
    u.s.n1 = 224;
    u.s.b2 = 54;
    u.s.b3 = 1;
    pr(sizeof u.s); for (i = 0; i < (int)sizeof u.b; i++) pr(u.b[i]);
    pr(u.s.b0);
    pr(u.s.n1);
    pr(u.s.b2);
    pr(u.s.b3);
}
struct S25 { long n0; };
union B25 { struct S25 s; unsigned char b[sizeof(struct S25)]; };
void t25(void) {
    union B25 u; int i;
    for (i = 0; i < (int)sizeof u.b; i++) u.b[i] = 0;
    u.s.n0 = -1;
    pr(sizeof u.s); for (i = 0; i < (int)sizeof u.b; i++) pr(u.b[i]);
    pr(u.s.n0);
}
struct S26 { int b0:5; unsigned long b1:19; unsigned short b2:4; signed int b3:2; };
union B26 { struct S26 s; unsigned char b[sizeof(struct S26)]; };
void t26(void) {
    union B26 u; int i;
    for (i = 0; i < (int)sizeof u.b; i++) u.b[i] = 0;
    u.s.b0 = -1;
    u.s.b1 = -180822;
    u.s.b2 = -1;
    u.s.b3 = 1;
    pr(sizeof u.s); for (i = 0; i < (int)sizeof u.b; i++) pr(u.b[i]);
    pr(u.s.b0);
    pr(u.s.b1);
    pr(u.s.b2);
    pr(u.s.b3);
}
struct S27 { unsigned b0:28; int b1:32; _Bool n2; };
union B27 { struct S27 s; unsigned char b[sizeof(struct S27)]; };
void t27(void) {
    union B27 u; int i;
    for (i = 0; i < (int)sizeof u.b; i++) u.b[i] = 0;
    u.s.b0 = -1;
    u.s.b1 = -878646309;
    u.s.n2 = 0;
    pr(sizeof u.s); for (i = 0; i < (int)sizeof u.b; i++) pr(u.b[i]);
    pr(u.s.b0);
    pr(u.s.b1);
    pr(u.s.n2);
}
struct S28 { char n0; _Bool :0; };
union B28 { struct S28 s; unsigned char b[sizeof(struct S28)]; };
void t28(void) {
    union B28 u; int i;
    for (i = 0; i < (int)sizeof u.b; i++) u.b[i] = 0;
    u.s.n0 = -49;
    pr(sizeof u.s); for (i = 0; i < (int)sizeof u.b; i++) pr(u.b[i]);
    pr(u.s.n0);
}
union S29 { unsigned short b0:8; signed int b1:28; int :12; unsigned char n3; unsigned long n4; unsigned char b5:3; };
union B29 { union S29 s; unsigned char b[sizeof(union S29)]; };
void t29(void) {
    union B29 u; int i;
    for (i = 0; i < (int)sizeof u.b; i++) u.b[i] = 0;
    u.s.b0 = -1;
    pr(sizeof u.s); for (i = 0; i < (int)sizeof u.b; i++) pr(u.b[i]);
    pr(u.s.b0);
}
int main(void) {
    t0();
    t1();
    t2();
    t3();
    t4();
    t5();
    t6();
    t7();
    t8();
    t9();
    t10();
    t11();
    t12();
    t13();
    t14();
    t15();
    t16();
    t17();
    t18();
    t19();
    t20();
    t21();
    t22();
    t23();
    t24();
    t25();
    t26();
    t27();
    t28();
    t29();
    return 0;
}
