// error: duplicate case value
int main(void) { unsigned x = 1; switch (x) { case -1: break; case 0xFFFFFFFF: x = 0; } return x; }
