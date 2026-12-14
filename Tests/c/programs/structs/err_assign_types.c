// error: incompatible type for an assignment
struct S { int x; };
struct T { int x; };
int main(void) { struct S s; struct T t; t.x = 1; s = t; return s.x; }
