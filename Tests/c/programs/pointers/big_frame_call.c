int get(int *a, int i)
{
    return a[i];
}

int work(int seed, int a5, int a6)
{
    int buf[9000];
    int x = seed;
    for (int i = 0; i < 9000; i++) {
        x = (x * 1103 + 12345) % 65536;
        buf[i] = x;
    }
    return (get(buf, 0) + get(buf, 8999) + a5 * a6) % 256;
}

int main(void)
{
    return work(7, 2, 3);
}
