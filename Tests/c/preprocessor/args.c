#define F(a, b) [a|b]
#define G(a) <a>
#define N() nothing
#define ID(x) x
F(1, 2) F((1, 2), 3) F(, ) F(a b, c d)
G() G( ) G(G(1)) G((,))
N() N( )
F(1,
  2)
G
(3)
G /* comment */ (4)
int G = 1; int ID = G + ID;
ID(ID)(5)
F(ID(1), ID(ID(2)))
