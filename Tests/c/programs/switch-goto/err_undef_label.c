// error: label 'M' used but not defined
int main(void) { int x = 0; L: x++; if (x < 3) goto L; goto M; return x; }
