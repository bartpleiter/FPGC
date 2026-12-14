/* switch_many.c: a switch with 48 cases, each with an inner break, in an
 * endless loop that a default case leaves. b32cc crashed on it in mem2reg ("stack smashing
 * detected"; Lua's luaV_execute in lvm.c has the same shape).
 * The sum is checked against gcc -m32. */
#include <stdio.h>

static int calls;

static int g(int v) {
  calls++;
  return v * 7 + 3;
}

static int f(const int *p, int n) {
  int x = 0;
  int y = 1;
  for (;;) {
    int op = *p++;
    switch (op & 255) {
      case 0: { if (x > 1) break; y = g(x + 0); x = (x + y) % 9; break; }
      case 1: { if (x > 2) break; y = g(x + 1); x = (x + y) % 9; break; }
      case 2: { if (x > 3) break; y = g(x + 2); x = (x + y) % 9; break; }
      case 3: { if (x > 4) break; y = g(x + 3); x = (x + y) % 9; break; }
      case 4: { if (x > 5) break; y = g(x + 4); x = (x + y) % 9; break; }
      case 5: { if (x > 6) break; y = g(x + 5); x = (x + y) % 9; break; }
      case 6: { if (x > 7) break; y = g(x + 6); x = (x + y) % 9; break; }
      case 7: { if (x > 1) break; y = g(x + 7); x = (x + y) % 9; break; }
      case 8: { if (x > 2) break; y = g(x + 8); x = (x + y) % 9; break; }
      case 9: { if (x > 3) break; y = g(x + 9); x = (x + y) % 9; break; }
      case 10: { if (x > 4) break; y = g(x + 10); x = (x + y) % 9; break; }
      case 11: { if (x > 5) break; y = g(x + 11); x = (x + y) % 9; break; }
      case 12: { if (x > 6) break; y = g(x + 12); x = (x + y) % 9; break; }
      case 13: { if (x > 7) break; y = g(x + 13); x = (x + y) % 9; break; }
      case 14: { if (x > 1) break; y = g(x + 14); x = (x + y) % 9; break; }
      case 15: { if (x > 2) break; y = g(x + 15); x = (x + y) % 9; break; }
      case 16: { if (x > 3) break; y = g(x + 16); x = (x + y) % 9; break; }
      case 17: { if (x > 4) break; y = g(x + 17); x = (x + y) % 9; break; }
      case 18: { if (x > 5) break; y = g(x + 18); x = (x + y) % 9; break; }
      case 19: { if (x > 6) break; y = g(x + 19); x = (x + y) % 9; break; }
      case 20: { if (x > 7) break; y = g(x + 20); x = (x + y) % 9; break; }
      case 21: { if (x > 1) break; y = g(x + 21); x = (x + y) % 9; break; }
      case 22: { if (x > 2) break; y = g(x + 22); x = (x + y) % 9; break; }
      case 23: { if (x > 3) break; y = g(x + 23); x = (x + y) % 9; break; }
      case 24: { if (x > 4) break; y = g(x + 24); x = (x + y) % 9; break; }
      case 25: { if (x > 5) break; y = g(x + 25); x = (x + y) % 9; break; }
      case 26: { if (x > 6) break; y = g(x + 26); x = (x + y) % 9; break; }
      case 27: { if (x > 7) break; y = g(x + 27); x = (x + y) % 9; break; }
      case 28: { if (x > 1) break; y = g(x + 28); x = (x + y) % 9; break; }
      case 29: { if (x > 2) break; y = g(x + 29); x = (x + y) % 9; break; }
      case 30: { if (x > 3) break; y = g(x + 30); x = (x + y) % 9; break; }
      case 31: { if (x > 4) break; y = g(x + 31); x = (x + y) % 9; break; }
      case 32: { if (x > 5) break; y = g(x + 32); x = (x + y) % 9; break; }
      case 33: { if (x > 6) break; y = g(x + 33); x = (x + y) % 9; break; }
      case 34: { if (x > 7) break; y = g(x + 34); x = (x + y) % 9; break; }
      case 35: { if (x > 1) break; y = g(x + 35); x = (x + y) % 9; break; }
      case 36: { if (x > 2) break; y = g(x + 36); x = (x + y) % 9; break; }
      case 37: { if (x > 3) break; y = g(x + 37); x = (x + y) % 9; break; }
      case 38: { if (x > 4) break; y = g(x + 38); x = (x + y) % 9; break; }
      case 39: { if (x > 5) break; y = g(x + 39); x = (x + y) % 9; break; }
      case 40: { if (x > 6) break; y = g(x + 40); x = (x + y) % 9; break; }
      case 41: { if (x > 7) break; y = g(x + 41); x = (x + y) % 9; break; }
      case 42: { if (x > 1) break; y = g(x + 42); x = (x + y) % 9; break; }
      case 43: { if (x > 2) break; y = g(x + 43); x = (x + y) % 9; break; }
      case 44: { if (x > 3) break; y = g(x + 44); x = (x + y) % 9; break; }
      case 45: { if (x > 4) break; y = g(x + 45); x = (x + y) % 9; break; }
      case 46: { if (x > 5) break; y = g(x + 46); x = (x + y) % 9; break; }
      case 47: { if (x > 6) break; y = g(x + 47); x = (x + y) % 9; break; }
      default:
        return x * 1000 + y + n;
    }
    n--;
  }
}

int main(void) {
  int ops[200];
  int i;
  int total = 0;
  for (i = 0; i < 199; i++)
    ops[i] = (i * 37 + 11) % 48;
  ops[199] = 255;
  total += f(ops, 199);
  for (i = 0; i < 199; i++)
    ops[i] = (i * 13 + 5) % 48 + 256 * i;
  total += f(ops, 50);
  ops[0] = 200;
  total += f(ops, 1);
  printf("total %d calls %d\n", total, calls);
  return 0;
}
