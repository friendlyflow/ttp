// dynup: dynamic_cast<B *> to a base: no call, a static cast (batch 4 item 3)
struct B { virtual ~B () {} int b; };
struct D : B { int d; };
int g (D *p) { B *b = dynamic_cast<B *> (p); return b->b; }
int main () { D x; x.b = 1; x.d = 2; return g (&x); }
