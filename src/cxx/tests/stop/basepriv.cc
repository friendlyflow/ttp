// stops: 'A::x' is private within this context
// a base's private member named in the derived class's method: g++ stops (as csema's message)
struct A { private: int x; public: A () : x (1) {} };
struct B : A { int get () { return x; } };
int main () { B b; return b.get (); }
