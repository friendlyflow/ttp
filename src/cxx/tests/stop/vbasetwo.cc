// stops, not yet: a virtual base class with a second dynamic base
// (Q22, batch 3: step (c) puts the vcall offsets in the virtual base's one vtable group; V's part Y has a group of its own,
// whose vcall offsets are not yet, so csema stops on a virtual base with a dynamic base after its primary one)
extern "C" int printf (const char *, ...);
struct X { int x; X () : x (1) {} virtual int f () { return x; } };
struct Y { int y; Y () : y (2) {} virtual int g () { return y; } };
struct V : X, Y { int v; V () : v (3) {} };
struct C : virtual V { int c; C () : c (4) {} int g () override { return c * 10 + y; } };
int main () { C c; Y *p = &c; printf ("%d %d\n", p->g (), c.f ()); return 0; }
