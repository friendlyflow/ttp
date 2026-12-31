// a copy of a base's part (slicing) keeps the copy's own vptr: a call through its address is the base's own function,
// for the first base and a later one, by the implicit copy constructor (an implicit operator= of a dynamic class: csema's
// "not yet", Q8)
#include <stdio.h>
struct A { int a; A () : a (1) {} virtual int f () { return a; } };
struct B { int b; B () : b (2) {} virtual int g () { return b; } };
struct C : A, B { int c; C () : c (3) {} int f () override { return 10 + c; } int g () override { return 20 + c; } };
static int call_f (A *p) { return p->f (); }
static int call_g (B *p) { return p->g (); }
int main ()
{
  C o;
  B *pb = &o;
  A *pa = &o;
  B b1 = *pb;
  A a1 = *pa;
  C o2 = o;
  B *pb2 = &o2;
  printf ("%d %d %d %d %d %d\n", call_g (pb), call_f (pa), call_g (&b1), call_f (&a1), call_g (pb2), call_f (&o2));
  return 0;
}
