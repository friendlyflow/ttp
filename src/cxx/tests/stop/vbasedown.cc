// stops: a conversion down from a virtual base
// (Q22, batch 3: static_cast down from a virtual base, which g++ refuses: because the base is virtual)
struct A { int a; virtual ~A () {} };
struct B : virtual A { virtual int f () { return 1; } };
int main () { B b; A *p = &b; B *q = static_cast<B *> (p); return q->f (); }
