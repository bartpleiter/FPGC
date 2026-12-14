// error: initializer is not constant
int main(void) { static int *p = &(int){1}; return *p; }
