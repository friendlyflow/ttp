// virtual bases, step (a) (Q22, batch 3): each class's own virtual bases after its non-virtual part, the vbase offsets
// in its vtable (read as g++ lays them out), a field of a virtual base and a conversion to one through an address,
// its virtual functions through it (thunks), the virtual bases built first and destroyed last, a null address kept null;
// as g++'s
#include <stdio.h>
static int trail;
struct A { int a; A () : a (7) { trail = trail * 10 + 1; } virtual int f () { return a; } virtual ~A () { trail = trail * 10 + 8; } };
struct X { long x; X () : x (9) { trail = trail * 10 + 2; } virtual long g () { return x; } virtual ~X () {} };
struct P { short p; };
struct B1 : virtual A { int b; B1 () : b (3) { trail = trail * 10 + 3; } int f () override { return a * 10 + b; } ~B1 () { trail = trail * 10 + 9; } };
struct C : virtual A, virtual X { char c; C () : c (4) { trail = trail * 10 + 4; } long g () override { return x + c; } virtual int h () { return a + c; } };
struct E : P, virtual A { int e; E () : e (5) { p = 6; trail = trail * 10 + 5; } virtual int k () { return e + p + a; } };
// the vbase offset i of the object at o, as its vtable holds it (the first next to the offset to top)
static long vbo (void *o, int i) { return (*(long **) o)[-3 - i]; }
static long off (void *base, void *o) { return (char *) base - (char *) o; }
static int geta (B1 *q) { return q->a; }
static void seta (B1 *q, int v) { q->a = v; }
static A *toa (C *q) { return q; }
static X *tox (C *q) { return q; }
static int eget (E *q) { return q->a * 100 + q->e * 10 + q->p; }
int main ()
{
  int ps = (int) sizeof (void *);
  B1 b;
  printf ("%d\n", trail);
  trail = 0;
  C c;
  printf ("%d\n", trail);
  trail = 0;
  E e;
  printf ("%d\n", trail);
  A *ab = &b, *ac = toa (&c), *ae = &e;
  X *xc = tox (&c);
  printf ("%d %d %d %d\n", vbo (&b, 0) == off (ab, &b), vbo (&c, 0) == off (ac, &c), vbo (&c, 1) == off (xc, &c), vbo (&e, 0) == off (ae, &e));
  printf ("%d %d %d %d\n", off (ab, &b) == 2 * ps, (int) sizeof (B1) == 4 * ps, off (ac, &c) == 2 * ps, off (xc, &c) == 4 * ps);
  printf ("%d %d %d\n", (int) sizeof (C) == 6 * ps, off (ae, &e) == (ps == 8 ? 16 : 12), (int) sizeof (E) == (ps == 8 ? 32 : 20));
  printf ("%d %d %d %d\n", geta (&b), ab->f (), b.f (), ab->a);
  seta (&b, 8);
  printf ("%d %d %d\n", b.a, ab->f (), geta (&b));
  printf ("%d %ld %ld %d %d\n", ac->f (), xc->g (), c.g (), c.h (), c.a);
  printf ("%d %d %d %d\n", eget (&e), e.k (), ae->f (), ae->a);
  trail = 0;
  A *h = new B1;
  printf ("%d %d\n", trail, h->f ());
  trail = 0;
  delete h;
  printf ("%d\n", trail);
  trail = 0;
  /* a null address converted to a virtual base stays null, its vtable not read */
  volatile long z = 0;
  C *nc = (C *) z; B1 *nb = (B1 *) z;
  A *na = nc; X *nx = nc; A *nb1 = nb;
  printf ("%d %d %d\n", na == 0, nx == 0, nb1 == 0);
  return 0;
}
