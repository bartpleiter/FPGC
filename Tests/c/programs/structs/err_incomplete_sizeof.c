// error: invalid use of incomplete type 'struct S'
struct S;
int main(void) { return sizeof(struct S); }
