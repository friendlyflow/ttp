// stops, not yet: a nearly empty virtual base class
// (Q22, batch 3: a virtual base whose only member is its vptr, which Itanium may share as a primary base; 0 in gdb-17.2's
// own sources and libstdc++'s streams: tui_win_info and basic_ios have fields)
extern "C" int printf (const char *, ...);
struct W { virtual int f () { return 1; } };
struct A : virtual W { int a; A () : a (4) {} int f () override { return a; } };
struct D : A {};
int main () { D d; W *p = &d; printf ("%d\n", p->f ()); return 0; }
