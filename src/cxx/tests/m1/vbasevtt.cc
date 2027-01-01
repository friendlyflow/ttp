// virtual bases, step (b) (Q22, batch 3): a base part with virtual bases built and destroyed by its constructor's and
// destructor's base variants, which leave the virtual bases out and set its vptrs from the VTT (its construction
// vtable's): in its constructor and destructor a virtual call runs its own class's function and a field of a virtual
// base is found where the most derived class has it; the most derived class builds every virtual base first (one its
// init names by the constructor named), destroys them last; a copy; as g++'s
#include <stdio.h>
static int trail;
struct A {
  int a;
  A () : a (7) { trail = trail * 10 + 1; }
  A (int x) : a (x) { trail = trail * 10 + 2; }
  ~A () { trail = trail * 10 + 8; }
  virtual int f () { return a; }
  virtual int k () { return 100 + a; }
};
struct C : virtual A {
  int c, seen, gone;
  C () : c (3), seen (0), gone (0) { trail = trail * 10 + 3; A *p = this; seen = p->f () * 1000 + g () * 100 + a * 10 + p->k () % 10; }
  ~C () { trail = trail * 10 + 4; A *p = this; gone = p->f () * 100 + g () * 10 + a; printf ("gone %d\n", gone); }
  virtual int g () { return c; }
};
struct D : C {
  int d;
  D () : A (5), d (9) { trail = trail * 10 + 6; }
  ~D () { trail = trail * 10 + 7; }
  int f () override { return d; }
  int g () override { return d + 1; }
};
struct P { long p; P () : p (2) {} virtual int h () { return 40 + (int) p; } };
struct E : P, C {
  int e;
  E () : e (11) { trail = trail * 10 + 9; }
  int g () override { return e; }
};
static long off (void *a, void *o) { return (char *) a - (char *) o; }
int main ()
{
  long ps = (long) sizeof (void *);
  {
    C c;
    A *p = &c;
    printf ("%d %d %d %d\n", trail, c.seen, p->f (), c.g ());
    trail = 0;
  }
  printf ("%d\n", trail);
  trail = 0;
  {
    D d;
    A *p = &d;
    C *q = &d;
    printf ("%d %d %d %d %d %d\n", trail, d.seen, p->f (), q->g (), p->a, p->k ());
    printf ("%d %d\n", off ((A *) &d, &d) == (ps == 8 ? 24 : 20), (int) sizeof (D) == (ps == 8 ? 40 : 28));
    trail = 0;
    D d2 (d);
    A *p2 = &d2;
    printf ("%d %d %d %d\n", trail, d2.a, d2.c * 10 + d2.d, p2->f ());
    trail = 0;
  }
  printf ("%d\n", trail);
  trail = 0;
  {
    E e;
    A *p = &e;
    C *q = &e;
    P *r = &e;
    printf ("%d %d %d %d %d %d\n", trail, e.seen, p->f (), q->g (), r->h (), p->a);
    printf ("%d %d\n", off (q, &e) == (ps == 8 ? 16 : 8), off (p, &e) == (ps == 8 ? 40 : 28));
    trail = 0;
  }
  printf ("%d\n", trail);
  return 0;
}
