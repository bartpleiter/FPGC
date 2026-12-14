// error: alignment above 4 is not supported
struct A { int x __attribute__((__aligned__(8))); };
int main(void) { return sizeof(struct A) == 8; }
