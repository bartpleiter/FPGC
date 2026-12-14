// error: multiple default labels in one switch
int main(void) { int x = 1; switch (x) { default: x = 2; break; case 1: default: x = 3; } return x; }
