// error: attribute 'packed' is not supported
struct P { int a; int b; } __attribute__((packed));
struct O { char c; struct P p; };
int main(void) { return sizeof(struct O) == 9; }
