// virtual bases, step (c) (Q22, batch 3): D names A as its own virtual base and has it again through C: C is a base
// part, built by its base variant (A not again), whose override of A's f is reached through C's virtual thunk; as g++'s
extern "C" int printf (const char *, ...);
struct A { int a; A () : a (7) {} virtual int f () { return a; } };
struct C : virtual A {
  int c;
  C () : c (3) { A *p = this; printf ("%d\n", p->f ()); }
  int f () override { return c * 10 + a; }
};
struct D : C, virtual A { int d; D () : d (5) {} };
int main () { D d; A *p = &d; printf ("%d %d\n", p->f (), d.a); return 0; }
