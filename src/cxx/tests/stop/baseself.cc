// stops: incomplete
// a class as its own base: g++ stops (invalid use of incomplete type 'struct A')
struct A : A { int x; };
int main () { A a; return 0; }
