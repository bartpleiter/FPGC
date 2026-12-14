// error: error
union U { int a; char c; };
int main(void) { union U u = 5; return u.a; }
