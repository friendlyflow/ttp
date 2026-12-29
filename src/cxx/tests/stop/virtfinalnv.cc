// stops: marked 'final', but is not virtual
// final on a method that is not virtual: g++ stops (as csema's message)
struct A { int f () final { return 1; } };
int main () { A a; return a.f (); }
