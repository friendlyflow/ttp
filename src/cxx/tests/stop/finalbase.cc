// stops: a class derived from a final class
// a class derived from a final class: g++ refuses it (cannot derive from 'final' base)
struct A final { int x; };
struct B : A { int y; };
int main () { B b; return 0; }
