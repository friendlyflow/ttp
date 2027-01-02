// dyndown: dynamic_cast<D *> down to the object's class (batch 4 item 3)
struct B { virtual ~B () {} int b; };
struct D : B { int d; };
int f (B *p) { D *d = dynamic_cast<D *> (p); return d ? d->d : -1; }
int main () { D x; x.b = 1; x.d = 2; return f (&x); }
