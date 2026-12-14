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

int g[4] = { 10, 20, 30, 40 };
int x = 7;
char *msg = "message";
int *p0 = g;
int *p2 = &g[2];
int *p3 = g + 3;
int *p1 = &g[3] - 2;
char *mid = "abcdef" + 2;
int *px = &x;
int *pz = 0;
void *pv = &x;

int main(void)
{
    ps(msg);
    pi(*p0); pi(*p1); pi(*p2); pi(*p3);
    ps(mid);
    pi(*px);
    pi(pz == 0);
    pi(*(int *)pv);
    *p2 = 99;
    pi(g[2]);
    return *px + (p3 - p0);
}
