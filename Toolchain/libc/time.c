#include <time.h>
#include <stddef.h>

static volatile unsigned *const dev = (volatile unsigned *)0xFFFF8100u;
static unsigned long long cyc(void) {
    unsigned lo, hi;
    dev[0] = 0; /* SNAPSHOT */
    lo = dev[1]; hi = dev[2];
    return ((unsigned long long)hi << 32) | lo;
}
#include <sys/time.h>

int gettimeofday(struct timeval *tp, struct timezone *tzp) /* the time
 * since reset, as time() gives it (for Doom) */
{
    unsigned long long c = cyc();
    if (tp) {
        tp->tv_sec = (time_t)(c / 1000000000ULL);
        tp->tv_usec = (suseconds_t)(c % 1000000000ULL);
    }
    if (tzp) {
        tzp->tz_minuteswest = 0;
        tzp->tz_dsttime = 0;
    }
    return 0;
}

time_t time(time_t *tloc) {
    time_t t = (time_t)(cyc() / 1000000000ULL); /* core cycles run near 1 GHz */
    if (tloc) *tloc = t;
    return t;
}

static int leap(int y) {
    return (y % 4 == 0 && y % 100 != 0) || y % 400 == 0;
}
static struct tm the_tm;
struct tm *localtime(const time_t *t) {
    unsigned long long d, secs;
    int mon, y;
    static const int mdays[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (!t)
        return NULL;
    secs = (unsigned long long)*t;
    d = secs / 86400ULL; /* days since 1970-01-01, a Thursday */
    the_tm.tm_hour = (int)(secs / 3600ULL % 24ULL);
    the_tm.tm_min = (int)(secs / 60ULL % 60ULL);
    the_tm.tm_sec = (int)(secs % 60ULL);
    the_tm.tm_wday = (int)((d + 4) % 7);
    for (y = 1970; d >= (unsigned)(365 + leap(y)); y++)
        d -= (unsigned)(365 + leap(y));
    the_tm.tm_year = y - 1900;
    the_tm.tm_yday = (int)d;
    for (mon = 0;; mon++) {
        int m = mdays[mon] + (mon == 1 && leap(y) ? 1 : 0);
        if (d < (unsigned)m)
            break;
        d -= (unsigned)m;
    }
    the_tm.tm_mon = mon;
    the_tm.tm_mday = (int)d + 1;
    the_tm.tm_isdst = 0;
    return &the_tm;
}

struct tm *gmtime(const time_t *t) {
    return localtime(t);
}

clock_t clock(void) {
    return (clock_t)cyc();
}

double difftime(time_t a, time_t b) { return (double)a - (double)b; }
/* days from 1970-01-01 of a proleptic Gregorian date, for any field
 * values (Howard Hinnant's algorithm), so mktime can bring out-of-range fields
 * into range itself (C99 7.23.2.3p2) without reading a month table past its end */
static long days_from_civil(long y, int m, long d) {
    long era, yoe, doy, doe;
    y -= m <= 2;
    era = (y >= 0 ? y : y - 399) / 400;
    yoe = y - era * 400;
    doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + doe - 719468;
}
static void civil_from_days(long z, long *yp, int *mp, long *dp) { /* m 1..12 */
    long era, doe, yoe, yy, doy, mp5;
    z += 719468;
    era = (z >= 0 ? z : z - 146096) / 146097;
    doe = z - era * 146097;
    yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    yy = yoe + era * 400;
    doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    mp5 = (5 * doy + 2) / 153;
    *dp = doy - (153 * mp5 + 2) / 5 + 1;
    *mp = (int)(mp5 < 10 ? mp5 + 3 : mp5 - 9); /* the false branch added mp5 twice, so Jan/Feb (mp5 >= 10) were wrong */
    *yp = yy + (*mp <= 2);
}

time_t mktime(struct tm *t) { /* normalises the fields, sets tm_wday and tm_yday
                                 (C99 7.23.2.3); the seconds from 1970-01-01 */
    long secs = (long)t->tm_sec + (long)t->tm_min * 60L + (long)t->tm_hour * 3600L;
    long yy = t->tm_year + 1900L, days;
    int mm = t->tm_mon + 1;
    while (mm > 12) { mm -= 12; yy++; } /* tm_mon outside [0, 11] carries into the year */
    while (mm < 1) { mm += 12; yy--; }
    days = days_from_civil(yy, mm, t->tm_mday);
    long z = days * 86400L + secs, day, sod, y, d, wd, yd;
    int m;
    day = z / 86400L;
    sod = z % 86400L;
    if (sod < 0) { /* floor: the time of day is in [0, 86400) */
        sod += 86400L;
        day -= 1;
    }
    civil_from_days(day, &y, &m, &d);
    yd = day - days_from_civil(y, 1, 1); /* the year's first day, not the month's */
    wd = (day + 4) % 7; /* 1970-01-01 was a Thursday */
    if (wd < 0)
        wd += 7;
    t->tm_year = (int)(y - 1900);
    t->tm_mon = (int)m - 1;
    t->tm_mday = (int)d;
    t->tm_hour = (int)(sod / 3600L);
    t->tm_min = (int)(sod / 60L % 60L);
    t->tm_sec = (int)(sod % 60L);
    t->tm_wday = (int)wd;
    t->tm_yday = (int)yd;
    return (time_t)z;
}
static char *sf(char *s, char *e, unsigned v, int w) { /* v as w digits, zero-padded;
    d[12] holds any unsigned int, so a year of 8 digits or more no longer overflows */
    char d[12]; int k = 0;
    do { d[k++] = '0' + v % 10; v /= 10; } while (v); /* digits, low first */
    while (k < w) d[k++] = '0';
    while (k && s < e) *s++ = d[--k];
    return s;
}
/* the value of one % conversion and the number of digits it takes (%Y as
   many as the year has); -1 when c is not a conversion */
/* ISO 8601 / C99 7.23.3.5p4: week number (1..53) and ISO year; week 1 is
   the week holding the year's first Thursday, and %G is that week's year */
static void sf_iso(const struct tm *t, int *wkp, int *yp) {
    int y = t->tm_year + 1900, yday = t->tm_yday;
    int isod = ((t->tm_wday + 6) % 7 + 7) % 7; /* Monday 0 .. Sunday 6 */
    int th = yday + 3 - isod; /* day-of-year of this week's Thursday */
    if (th >= (leap(y) ? 366 : 365)) { y++; yday -= leap(y - 1) ? 366 : 365; }
    else if (th < 0) { y--; yday += leap(y) ? 366 : 365; }
    {
        int isoj = ((isod - yday) % 7 + 7) % 7; /* Jan 1 of year y, Monday 0 */
        int mon0 = 3 - (isoj + 3) % 7; /* day-of-year of week 1's Monday */
        int w = yday - mon0, q = w / 7;
        if (w < 0 && w % 7)
            q--;
        *wkp = q + 1;
        *yp = y;
    }
}
static int sf_num(const struct tm *t, char c, unsigned *vp) {
    int w = 2, k, h = t->tm_hour;
    unsigned v, u;
    if (c == 'Y') { v = (unsigned)(t->tm_year + 1900); w = 4; }
    else if (c == 'y') v = (unsigned)((t->tm_year + 1900) % 100);
    else if (c == 'C') v = (unsigned)((t->tm_year + 1900) / 100);
    else if (c == 'I') v = (unsigned)(h % 12 ? h % 12 : 12);
    else if (c == 'j') { v = (unsigned)(t->tm_yday + 1); w = 3; }
    else if (c == 'm') v = (unsigned)(t->tm_mon + 1);
    else if (c == 'd') v = (unsigned)t->tm_mday;
    else if (c == 'H') v = (unsigned)h;
    else if (c == 'M') v = (unsigned)t->tm_min;
    else if (c == 'S') v = (unsigned)t->tm_sec;
    /* %u (Mon 1 .. Sun 7) and %w (Sun 0) print one digit, unpadded */
    else if (c == 'u') { v = (unsigned)((t->tm_wday + 6) % 7 + 1); w = 1; }
    else if (c == 'w') { v = (unsigned)((t->tm_wday + 7) % 7); w = 1; }
    else if (c == 'U' || c == 'W') {
        int d = c == 'U' ? (t->tm_wday + 7) % 7 : ((t->tm_wday + 6) % 7 + 7) % 7;
        v = (unsigned)((t->tm_yday + 7 - d) / 7); /* week 1 starts at the first Sun/Mon */
    }
    else if (c == 'V' || c == 'G' || c == 'g') {
        int wk, iy;
        sf_iso(t, &wk, &iy);
        v = c == 'V' ? (unsigned)wk : c == 'G' ? (unsigned)iy : (unsigned)(iy % 100);
        if (c == 'G') w = 4;
    }
    else return -1;
    for (k = 0, u = v; u; u /= 10) /* the digits of v, at least w of them */
        k++;
    if (k < w)
        k = w;
    *vp = v;
    return k;
}
/* C99 7.23.3.5p7: the "C" locale's name conversions (%a %A %b %B %c %h
 * %p %r %x %X); their text into b, its length, or -1 when c is not one */
static int sf_put(char *b, const char *s) { int n = 0; while (s[n]) { b[n] = s[n]; n++; } return n; }
static char *sf2(char *b, int v) { b[0] = (char)('0' + v / 10 % 10); b[1] = (char)('0' + v % 10); return b + 2; }
static int sf_name(const struct tm *t, char c, char *b) {
    static const char *const wdn[7] = {"Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday"};
    static const char *const wds[7] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};
    static const char *const mon[12] = {"January", "February", "March", "April", "May", "June", "July", "August", "September", "October", "November", "December"};
    static const char *const mos[12] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
    char *q = b;
    int w = ((int)t->tm_wday % 7 + 7) % 7, m = ((int)t->tm_mon % 12 + 12) % 12;
    int h = t->tm_hour, h12 = h % 12 ? h % 12 : 12;
    switch (c) {
    case 'a': case 'A': return sf_put(b, c == 'a' ? wds[w] : wdn[w]);
    case 'b': case 'B': case 'h': return sf_put(b, c == 'b' || c == 'h' ? mos[m] : mon[m]);
    case 'p': return sf_put(b, h >= 0 && h < 12 ? "AM" : "PM");
    case 'e': /* the day of the month, space-padded to two */
        *q++ = t->tm_mday < 10 ? ' ' : (char)('0' + t->tm_mday / 10);
        *q++ = (char)('0' + t->tm_mday % 10);
        return (int)(q - b);
    case 'X': case 'T': /* %H:%M:%S (%T is the same) */
        q = sf2(q, h); *q++ = ':'; q = sf2(q, t->tm_min); *q++ = ':'; q = sf2(q, t->tm_sec);
        return (int)(q - b);
    case 'x': /* %m/%d/%y */
        q = sf2(q, m + 1); *q++ = '/'; q = sf2(q, t->tm_mday); *q++ = '/'; q = sf2(q, (t->tm_year + 1900) % 100);
        return (int)(q - b);
    case 'n': *q++ = '\n'; return 1; /* %n %t are the characters themselves */
    case 'z': return sf_put(b, "+0000"); /* UTC is the only zone */
    case 'Z': return sf_put(b, "UTC");
    case 't': *q++ = '\t'; return 1;
    case 'D': /* %m/%d/%y */
        q = sf2(q, m + 1); *q++ = '/'; q = sf2(q, t->tm_mday); *q++ = '/'; q = sf2(q, (t->tm_year + 1900) % 100);
        return (int)(q - b);
    case 'F': /* %Y-%m-%d */
        q = sf(q, q + 32, (unsigned)(t->tm_year + 1900), 4); *q++ = '-';
        q = sf2(q, m + 1); *q++ = '-'; q = sf2(q, t->tm_mday);
        return (int)(q - b);
    case 'R': /* %H:%M */
        q = sf2(q, h); *q++ = ':'; q = sf2(q, t->tm_min);
        return (int)(q - b);
    case 'r': /* %I:%M:%S %p */
        q = sf2(q, h12); *q++ = ':'; q = sf2(q, t->tm_min); *q++ = ':'; q = sf2(q, t->tm_sec);
        *q++ = ' '; q += sf_put(q, h >= 0 && h < 12 ? "AM" : "PM");
        return (int)(q - b);
    case 'c': /* %a %b %e %H:%M:%S %Y */
        q += sf_put(q, wds[w]); *q++ = ' '; q += sf_put(q, mos[m]); *q++ = ' ';
        *q++ = t->tm_mday < 10 ? ' ' : (char)('0' + t->tm_mday / 10);
        *q++ = (char)('0' + t->tm_mday % 10);
        *q++ = ' ';
        q = sf2(q, h); *q++ = ':'; q = sf2(q, t->tm_min); *q++ = ':'; q = sf2(q, t->tm_sec);
        *q++ = ' '; q = sf(q, q + 32, (unsigned)(t->tm_year + 1900), 4);
        return (int)(q - b);
    }
    return -1;
}
size_t strftime(char *s, size_t n, const char *fmt, const struct tm *t) {
    char *p, *e; const char *f; char nb[48];
    unsigned v; int k, need = 0;
    for (f = fmt; *f; f++) { /* first pass: the count; C99 7.23.3.5p3: a result
                                that does not fit returns 0, the array indeterminate */
        if (*f != '%') { need++; continue; }
        f++;
        if (!*f) { need++; break; }
        k = sf_name(t, *f, nb); /* the name conversions (7.23.3.5p7) */
        if (k < 0) {
            k = sf_num(t, *f, &v);
            need += k < 0 && *f != '%' ? 2 : k < 0 ? 1 : k; /* unknown: two chars, %%: one */
        } else need += k;
    }
    if ((size_t)need + 1 > n)
        return 0;
    p = s; e = s + n;
    for (f = fmt; *f;) {
        if (*f != '%') { *p++ = *f++; continue; }
        f++;
        if (!*f) { *p++ = '%'; break; }
        k = sf_name(t, *f, nb); /* the name conversions */
        if (k >= 0) { int i; for (i = 0; i < k; i++) *p++ = nb[i]; f++; continue; }
        k = sf_num(t, *f, &v);
        if (*f == '%') { *p++ = '%'; f++; continue; } /* %%: one % (before the
                                                        unknown check, or it emits two) */
        if (k < 0) { *p++ = '%'; *p++ = *f++; continue; } /* an unknown one: itself */
        f++;
        p = sf(p, e, v, k);
    }
    *p = 0;
    return (size_t)(p - s);
}
/* C99 7.23.3.2: ctime(t) is asctime(localtime(t)) */
char *ctime(const time_t *tloc) {
    return asctime(localtime(tloc));
}
/* C99 7.23.3.1: "Wkd Mmm dd hh:mm:ss yyyy\n", a static buffer */
char *asctime(const struct tm *t) {
    static char buf[26];
    static const char wday[] = "SunMonTueWedThuFriSat";
    static const char mon[] = "JanFebMarAprMayJunJulAugSepOctNovDec";
    const char *w = wday + 3 * t->tm_wday, *m = mon + 3 * t->tm_mon;
    int i;
    for (i = 0; i < 3; i++) buf[i] = w[i];
    buf[3] = ' ';
    for (i = 0; i < 3; i++) buf[4 + i] = m[i];
    buf[7] = ' ';
    buf[8] = t->tm_mday < 10 ? ' ' : (char)('0' + t->tm_mday / 10 % 10); /* " 1", glibc pads */
    buf[9] = (char)('0' + t->tm_mday % 10);
    buf[10] = ' ';
    buf[11] = (char)('0' + t->tm_hour / 10);
    buf[12] = (char)('0' + t->tm_hour % 10);
    buf[13] = ':';
    buf[14] = (char)('0' + t->tm_min / 10);
    buf[15] = (char)('0' + t->tm_min % 10);
    buf[16] = ':';
    buf[17] = (char)('0' + t->tm_sec / 10);
    buf[18] = (char)('0' + t->tm_sec % 10);
    buf[19] = ' ';
    {
        int y = t->tm_year + 1900;
        buf[20] = (char)('0' + y / 1000 % 10);
        buf[21] = (char)('0' + y / 100 % 10);
        buf[22] = (char)('0' + y / 10 % 10);
        buf[23] = (char)('0' + y % 10);
    }
    buf[24] = '\n';
    buf[25] = 0;
    return buf;
}
