// stops: is not a non-static data member or base class
// a mem-initializer naming a class that is no base: g++ stops (type 'C' is not a direct base of 'B')
struct A { int x; A (int i) : x (i) {} };
struct C { int z; C (int i) : z (i) {} };
struct B : A { int y; B () : A (1), C (2), y (3) {} };
int main () { B b; return b.y; }
