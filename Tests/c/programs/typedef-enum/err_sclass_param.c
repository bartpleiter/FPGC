// error: storage class not allowed here
int f(typedef int x) { return x; }
int main(void) { return 0; }
