// stops, not yet: a base class that overrides a function of its virtual base
// (Q22, batch 3) C's override of A's f called through A while the object is a D or an E (C a base part), and from
// C's constructor while C is built as D's base: right only with the base variants and the virtual thunks (steps (b),
// (c)); until then csema stops. g++ (x86_64) prints: 37 / 37 / 37 / 37 37 (an m1 test after (c))
extern "C" int printf (const char *, ...);
struct A { int a; A () : a (7) {} virtual int f () { return a; } };
struct C : virtual A {
  int c;
  C () : c (3) { A *p = this; printf ("%d\n", p->f ()); }
  int f () override { return c * 10 + a; }
};
struct D : C { int d; D () : d (5) {} };
struct E : C { int e; };
int main () { D d; A *p = &d; E e; A *q = &e; printf ("%d %d\n", p->f (), q->f ()); return 0; }
