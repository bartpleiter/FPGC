int putchar(int c);
void pr(int v) { unsigned u = v < 0 ? -(unsigned)v : (unsigned)v; char b[12]; int n = 0; if (v < 0) putchar(45); do { b[n++] = 48 + u % 10; u /= 10; } while (u); while (n) putchar(b[--n]); putchar(10); }
enum Color { RED, GREEN = 5, BLUE };
int on_uchar(unsigned char c) { switch (c) { case 255: return 1; case 300 - 256: return 2; case -1: return 3; default: return 0; } }
int on_uint(unsigned u) { switch (u) { case -1: return 1; case 0x80000000: return 2; case 7u: return 3; default: return 0; } }
int on_char(char c) { switch (c) { case -128: return 1; case 'a': return 2; case 127: return 3; } return 0; }
int on_enum(enum Color k) { switch (k) { case RED: return 10; case GREEN: return 11; case BLUE: return 12; } return 13; }
int on_short(short s) { switch (s) { case -32768: return 1; case 65535: return 2; case -1: return 3; } return 0; }
int on_bool(_Bool b) { switch (b) { case 1: return 7; case 0: return 8; } return 9; }
int main(void) {
    pr(on_uchar(255)); pr(on_uchar(44)); pr(on_uchar(0));
    pr(on_uint(0xFFFFFFFFu)); pr(on_uint(0x80000000u)); pr(on_uint(7)); pr(on_uint(8));
    pr(on_char(-128)); pr(on_char('a')); pr(on_char(127)); pr(on_char(0));
    pr(on_enum(RED)); pr(on_enum(GREEN)); pr(on_enum(BLUE)); pr(on_enum((enum Color)3));
    pr(on_short(-32768)); pr(on_short(-1)); pr(on_short(5));
    pr(on_bool(1)); pr(on_bool(0));
    return 0;
}
