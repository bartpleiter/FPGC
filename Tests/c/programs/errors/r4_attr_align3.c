// error: alignment must be a power of two
struct T { char c; } __attribute__((aligned(3)));
int main(void) { return sizeof(struct T); }
