// error: jump into the scope
int f(int n) {
    int r = 0;
    goto inside;
    {
        int a[n];
    inside:
        r = 1;
        a[0] = r;
    }
    return r;
}
int main(void) { return f(3) - 1; }
