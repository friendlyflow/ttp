// stops, not yet: a virtual base class without virtual functions
// (Q22, batch 3: a virtual base that has no vptr of its own; 0 in gdb-17.2's own sources and libstdc++'s streams, whose
// virtual bases, tui_win_info and basic_ios, are dynamic)
extern "C" int printf (const char *, ...);
struct W { int w; W () : w (3) {} };
struct A : virtual W { int a; A () : a (4) {} };
struct B : virtual W { int b; B () : b (5) {} };
struct D : A, B {};
int main () { D d; printf ("%d %d %d\n", d.w, d.a, d.b); return 0; }
