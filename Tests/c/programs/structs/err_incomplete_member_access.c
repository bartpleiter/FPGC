// error: invalid use of incomplete type 'struct S'
struct S;
struct S *p;
int main(void) { return p->a; }
