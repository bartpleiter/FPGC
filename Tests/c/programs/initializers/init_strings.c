int putchar(int c);
void pr(int v) { unsigned u = v < 0 ? -(unsigned)v : (unsigned)v; char b[12]; int n = 0; if (v < 0) putchar(45); do { b[n++] = 48 + u % 10; u /= 10; } while (u); while (n) putchar(b[--n]); putchar(10); }
void prs(char *s) { while (*s) putchar(*s++); putchar(10); }
struct Name { char n[6]; int id; };
struct Name names[] = { {"ann", 1}, {"bob"}, "cy", 3, {.id = 4, .n = "dee"} };
char grid[][3] = {"ab", {'c', 'd'}, "ef"};
char s1[] = {"xyz"};
char s2[5] = {"hi"};
unsigned char u3[] = "\x80\xff";
struct Msg { char *text; char code[4]; } msgs[2] = { {"hello", "ok"}, {.code = "no", .text = "bye"} };
int main(void) {
    struct Name loc[2] = { {"zed", 9}, "w" };
    char ls[] = {"local"};
    int i;
    for (i = 0; i < 4; i++) { prs(names[i].n); pr(names[i].id); }
    pr(sizeof names / sizeof names[0]);
    for (i = 0; i < 3; i++) pr(grid[i][0] + grid[i][1] + grid[i][2]);
    prs(s1); pr(sizeof s1); prs(s2); pr(s2[4]); pr(u3[0] + u3[1]); pr(sizeof u3);
    prs(msgs[0].text); prs(msgs[0].code); prs(msgs[1].text); prs(msgs[1].code);
    prs(loc[0].n); pr(loc[0].id); prs(loc[1].n); pr(loc[1].id); prs(ls); pr(sizeof ls);
    return sizeof grid;
}
