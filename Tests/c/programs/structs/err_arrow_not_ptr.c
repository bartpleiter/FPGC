// error: request for member 'x' in something not a struct or union
struct S { int x; };
int main(void) { struct S s; s.x = 1; return s->x; }
