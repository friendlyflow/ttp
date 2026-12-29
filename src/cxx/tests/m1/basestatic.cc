// M2 (Q18): a base's static method named by its class or alone in a derived method, the class's own by its name or by its class
#include <stdio.h>
struct A { int x; static int s () { return 4; } int g () const { return x; } ~A () {} };
struct B : A { int y; static int t () { return 5; } int f () const { return A::s () + s () + t () + B::t () + A::g () + g (); } };
int main () { B b; b.x = 1; b.y = 2; printf ("%d\n", b.f ()); return 0; }
