// error: attribute 'frobnicate' is not supported
int x __attribute__((frobnicate));
int main(void) { return x; }
