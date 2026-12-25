// stops: no such member: k
// a nested class declares a type, no member of its class: g++ refuses the program for its last line (A has no member k)
class A { struct B { int k; }; public: int get () const { return 1; } };
int main () { A a; return a.k; }
