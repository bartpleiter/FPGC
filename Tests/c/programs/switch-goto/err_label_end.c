// error: label at end of compound statement
int main(void) { int x = 0; { x = 1; done: } return x; }
