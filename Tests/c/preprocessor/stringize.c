#define s(x) #x
#define xs(x) s(x)
#define E
#define P +
#define I(x) x
#define f(x) [x]
#define g(x, y) x y
xs(a f(1)b)
xs(f(1)b)
xs( f( 1 ) )
xs(  a   +   b  )
xs(E a E b E)
xs(g(1,2)g(3,4))
s("a\n" 'b' '\'' "\\")
xs(a E+b)
xs((E)+)
xs(a(E +b))
xs(a(P))
xs(a P)
xs(a(I( b)))
xs(a( I(b)))
xs(a I(E)b)
xs(a(I(E)b))
s(  leading and trailing  )
s(/* c */ x /* d */ y)
s(a
b)
