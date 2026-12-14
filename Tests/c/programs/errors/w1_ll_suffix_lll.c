// error: invalid suffix
/* Syntax: an integer suffix may contain LL at most once (C99 6.4.4.1). */
int main(void)
{
    long long x = 1LLL;
    return (int)x;
}
