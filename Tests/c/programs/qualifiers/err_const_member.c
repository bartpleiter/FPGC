// error: assignment of read-only location
struct C { const int id; int v; }; int main(void) { struct C a = { 1, 2 }, b = { 3, 4 }; a = b; return a.v; }
