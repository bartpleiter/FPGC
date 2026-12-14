int putchar(int c);
void pr(int v) { unsigned u = v < 0 ? -(unsigned)v : (unsigned)v; char b[12]; int n = 0; if (v < 0) putchar(45); do { b[n++] = 48 + u % 10; u /= 10; } while (u); while (n) putchar(b[--n]); putchar(10); }
struct Rec { short id; char name[6]; int score; };
struct Rec recs[4];
int total(struct Rec *r, int n) { int t = 0; while (n--) t += (r++)->score; return t; }
int main(void) {
    int i;
    struct Rec local[3];
    struct Rec *p;
    for (i = 0; i < 4; i++) { recs[i].id = 100 + i; recs[i].score = i * 7; recs[i].name[0] = 65 + i; recs[i].name[5] = 0; }
    for (i = 0; i < 3; i++) { local[i] = recs[i + 1]; local[i].score *= 2; }
    pr(total(recs, 4)); pr(total(local, 3)); pr(sizeof recs); pr(sizeof local[0]);
    p = &recs[3];
    pr(p - recs); pr(p->id); pr((p - 2)->name[0]); pr(local[2].name[0]);
    pr((char *)&recs[1] - (char *)&recs[0]);
    p++;
    pr(p == recs + 4);
    return local[1].id;
}
