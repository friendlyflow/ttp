// stops: overriding final function
// an override of a function its base marked final: g++ stops (as csema's message)
struct A { virtual int f () { return 1; } };
struct B : A { int f () final { return 2; } };
struct C : B { int f () { return 3; } };
int main () { C c; return c.f (); }
