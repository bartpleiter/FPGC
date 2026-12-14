// error: too large
int main(void) { static int q[1 << 30][4]; q[0][0] = 1; return q[0][0]; }
