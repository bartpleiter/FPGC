// error: invalid floating constant
double main2(void) { return 0x1.8; }
int main(void) { return (int)main2(); }
