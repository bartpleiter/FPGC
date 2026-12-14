/* every C99 7.23.3.5 conversion in the "C" locale, on gmtime() values (no time zone)
   across year boundaries, where %U %W %V %G %g differ. %z and %Z are left out (time zone). */
#include <stdio.h>
#include <time.h>

int main(void) {
    static const long when[] = {0L, 951782400L, 978307199L, 978307200L, 1104537600L, 1135987200L,
                                1230681600L, 1262217600L, 1293753600L, 1356912000L, 1609372800L,
                                1609459200L, 1640995200L, 1704067199L, 1709210709L, 2147483647L};
    const char *conv = "aAbBcCdDeFgGhHIjmMnprRStTuUVwWxXyY%";
    char buf[128];
    int i;
    for (i = 0; i < (int)(sizeof when / sizeof when[0]); i++) {
        time_t t = (time_t)when[i];
        struct tm *tm = gmtime(&t);
        const char *c;
        printf("%ld:", when[i]);
        for (c = conv; *c; c++) {
            char f[3];
            size_t n;
            f[0] = '%'; f[1] = *c; f[2] = 0;
            n = strftime(buf, sizeof buf, f, tm);
            printf(" %c=[%s]%u", *c, buf, (unsigned)n);
        }
        printf("\n");
    }
    {   /* a midnight and a noon hour for %I and %p, a combined format, and a too-small array */
        time_t t = (time_t)1709164800L;
        struct tm *tm = gmtime(&t);
        printf("[%u] ", (unsigned)strftime(buf, sizeof buf, "%I %p %r|%D %T %R %F|%C%y %G-W%V-%u", tm));
        printf("%s\n", buf);
        tm->tm_hour = 12;
        strftime(buf, sizeof buf, "%I %p %r", tm);
        printf("%s\n", buf);
        printf("small %u\n", (unsigned)strftime(buf, 5, "%Y-%m", tm));
    }
    return 0;
}
