// error: duplicate case value
int main(void) { int x = 1; switch (x) { case 1: case 2: break; case 3 - 2: x = 0; } return x; }
