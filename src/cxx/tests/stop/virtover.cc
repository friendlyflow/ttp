// stops: marked 'override', but does not override
// override on a method whose base has no virtual function like it (another parameter type): g++ stops (as csema's message)
struct A { virtual int f (int x) { return x; } };
struct B : A { int f (long x) override { return 0; } };
int main () { B b; return b.f (1); }
