int putchar(int c);
void pr(int v) { unsigned u = v < 0 ? -(unsigned)v : (unsigned)v; char b[12]; int n = 0; if (v < 0) putchar(45); do { b[n++] = 48 + u % 10; u /= 10; } while (u); while (n) putchar(b[--n]); putchar(10); }
typedef int V3[3];
typedef int A[];
typedef char Name[8];
V3 g = {1, 2, 3};
A ga = {5, 6, 7, 8};
int sum(V3 v) { return v[0] + v[1] + v[2]; }
int main(void) {
    V3 a = {10, 20, 30};
    A b = {1, 2};
    A c = {1, 2, 3, 4, 5};
    Name n = "abc";
    V3 *pa = &a;
    pr(sum(a)); pr(sum(g)); pr(sizeof(V3)); pr(sizeof b); pr(sizeof c); pr(sizeof ga); pr(sizeof(Name));
    pr((*pa)[2]); pr(n[1]);
    return sizeof(A *);
}
