// error: conflicting 'aligned' attributes
struct __attribute__((aligned(2))) __attribute__((aligned(1))) S { char c; char d; char e; };
int main(void) { return sizeof(struct S) == 3; }
