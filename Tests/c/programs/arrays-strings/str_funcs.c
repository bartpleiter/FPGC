int putchar(int c);

void pu(unsigned v)
{
    char d[10];
    int n = 0;
    do { d[n] = '0' + v % 10; n++; v = v / 10; } while (v != 0);
    while (n > 0) { n--; putchar(d[n]); }
    putchar(' ');
}

void pi(int v)
{
    if (v < 0) { putchar('-'); { unsigned m = -(v + 1); pu(m + 1); }; } else pu(v);
}

void ps(char *s)
{
    while (*s) {
        putchar(*s);
        s++;
    }
    putchar(10);
}

int len(char *s)
{
    int n = 0;
    while (s[n])
        n++;
    return n;
}

int cmp(char *a, char *b)
{
    while (*a && *a == *b) {
        a++;
        b++;
    }
    return (unsigned char)*a - (unsigned char)*b;
}

char *cpy(char *d, char *s)
{
    char *r = d;
    while ((*d++ = *s++))
        ;
    return r;
}

int main(void)
{
    char buf[32];
    pi(len("hello"));
    pi(len(""));
    pi(cmp("abc", "abd") < 0);
    pi(cmp("abc", "abc"));
    pi(cmp("b", "abc") > 0);
    pi(cmp("\xff", "a") > 0);
    ps(cpy(buf, "copied string"));
    pi(len(buf));
    return len(cpy(buf + 2, "xy")) + buf[0];
}
