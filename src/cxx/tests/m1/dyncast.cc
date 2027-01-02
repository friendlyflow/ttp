// dyncast: dynamic_cast<D *> down from a base of a class with virtual functions, to the right class and to a
// sibling (0), by the runtime's __dynamic_cast (batch 4 item 3, Q23)
struct A { virtual ~A () { } int a = 5; };
struct S1 : A { int s = 13; };
struct Z : A { };
int main () { A *pa = new S1; A *pz = new Z; int r = dynamic_cast<S1 *> (pa) != 0; int q = dynamic_cast<S1 *> (pz) != 0; return r * 10 + q + 100 * (dynamic_cast<S1 *> (pa)->s == 13); }
