// stops: a destructor marked override that overrides nothing
// a destructor marked override whose base's destructor is not virtual: g++ refuses it (marked 'override', but does not override)
struct A { ~A () {} };
struct B : A { ~B () override {} };
int main () { B b; return 0; }
