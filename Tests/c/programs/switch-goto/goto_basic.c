int putchar(int c);
void pr(int v) { unsigned u = v < 0 ? -(unsigned)v : (unsigned)v; char b[12]; int n = 0; if (v < 0) putchar(45); do { b[n++] = 48 + u % 10; u /= 10; } while (u); while (n) putchar(b[--n]); putchar(10); }
int sum_to(int n) {
    int s = 0, i = 0;
loop:
    if (i > n) goto done;
    s += i;
    i++;
    goto loop;
done:
    return s;
}
int find(int t[3][4], int v) {
    int i, j;
    for (i = 0; i < 3; i++)
        for (j = 0; j < 4; j++)
            if (t[i][j] == v) goto found;
    return -1;
found:
    return i * 10 + j;
}
int main(void) {
    int t[3][4], i, j;
    for (i = 0; i < 3; i++) for (j = 0; j < 4; j++) t[i][j] = i * 4 + j + 1;
    pr(sum_to(10)); pr(sum_to(0)); pr(find(t, 7)); pr(find(t, 12)); pr(find(t, 13));
    goto skip;
    pr(999);
skip:
    pr(1);
    return sum_to(5);
}
