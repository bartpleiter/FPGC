#include <stdio.h>
#include <string.h>
/* C99 7.19.6.2: the conversions of the scanf family, through sscanf and fscanf */
int main(void) {
    int a = -1, b = -1, c = -1, n = -1, k;
    unsigned u = 0, ux = 0, uo = 0, uX = 0;
    short h = 0;
    signed char hh = 0;
    long l = 0;
    long long ll = 0;
    unsigned long long ull = 0;
    double d = 0, e = 0;
    float f = 0;
    char s[16], t[16], ch[4];
    FILE *fp;

    k = sscanf("  -42 0x1F 017", "%d %i %i", &a, &b, &c);
    printf("1: %d %d %d %d\n", k, a, b, c);
    k = sscanf("4294967295 ff 777 1A", "%u %x %o %X", &u, &ux, &uo, &uX);
    printf("2: %d %u %u %u %u\n", k, u, ux, uo, uX);
    k = sscanf("-32768 -128 -2147483647 -9000000000 18446744073709551615",
               "%hd %hhd %ld %lld %llu", &h, &hh, &l, &ll, &ull);
    printf("3: %d %d %d %ld %lld %llu\n", k, h, hh, l, ll, ull);
    k = sscanf("12345678", "%3d%2d%d", &a, &b, &c);
    printf("4: %d %d %d %d\n", k, a, b, c);
    k = sscanf("hello world", "%5s %3s%n", s, t, &n);
    printf("5: %d %s %s %d\n", k, s, t, n);
    memset(ch, 0, sizeof ch);
    k = sscanf("abc", "%2c", ch);
    printf("6: %d [%s]\n", k, ch);
    k = sscanf("abc,def;", "%[a-c],%[^;]", s, t);
    printf("7: %d %s %s\n", k, s, t);
    k = sscanf("3.25 -1e3 0.5", "%lf %le %f", &d, &e, &f);
    printf("8: %d %g %g %g\n", k, d, e, (double)f);
    k = sscanf("7 8 9", "%*d %d %d", &a, &b);
    printf("9: %d %d %d\n", k, a, b);
    k = sscanf("50%", "%d%%", &a);
    printf("10: %d %d\n", k, a);
    a = -1;
    k = sscanf("x12", "%d", &a);
    printf("11: %d %d\n", k, a);
    k = sscanf("", "%d", &a);
    printf("12: %d\n", k);
    k = sscanf("   ", "%d", &a);
    printf("13: %d\n", k);
    k = sscanf("12 abc", "%d %d", &a, &b);
    printf("14: %d %d\n", k, a);
    k = sscanf("key = value", "%s = %s", s, t);
    printf("15: %d %s %s\n", k, s, t);

    fp = fopen("scan_conv.txt", "w");
    if (!fp) { printf("cannot write\n"); return 0; }
    fputs("10 2.5 word\n-3\n", fp);
    fclose(fp);
    fp = fopen("scan_conv.txt", "r");
    if (fp) {
        k = fscanf(fp, "%d %lf %15s", &a, &d, s);
        printf("16: %d %d %g %s\n", k, a, d, s);
        k = fscanf(fp, "%d", &b);
        printf("17: %d %d\n", k, b);
        k = fscanf(fp, "%d", &b);
        printf("18: %d\n", k);
        fclose(fp);
    }
    remove("scan_conv.txt");
    return 0;
}
