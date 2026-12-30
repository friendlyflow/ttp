// stops: an override of a final destructor
// a class whose base's virtual destructor is final: g++ refuses it (overriding final function)
struct A { virtual ~A () final {} };
struct B : A { ~B () {} };
int main () { B b; return 0; }
