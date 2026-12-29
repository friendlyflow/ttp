// stops: 'A::x' is protected within this context
// a base's protected member named outside the classes derived from it: g++ stops (as csema's message)
struct A { protected: int x; public: A () : x (1) {} };
struct B : A { int get () { return x; } };
int main () { B b; return b.x; }
