// stops: a class named twice as a base
// one class named twice in a class's bases: g++ stops (duplicate base type 'A' invalid)
struct A { int x; };
struct B : A, A { int y; };
int main () { B b; return b.y; }
