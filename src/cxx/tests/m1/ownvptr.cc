// a class with a vptr of its own whose bases have none (Q22, batch 3): the vptr at 0, the bases after it in their
// order (an empty one at 0), a POD base's tail padding kept, another's reused; fields, methods, conversions both
// ways, virtual calls and delete, as g++'s
#include <stdio.h>
static int trail;
struct E { int e; int ge () const { return e; } };
struct F { };
struct G { char g; };
struct P { int a; char b; };
struct N { int a; char b; N () : a (6), b (7) { trail = trail * 10 + 6; } };
struct D : E { int d; D () : d (3) { e = 1; } virtual int f () { return e * 10 + d; } virtual ~D () { trail = trail * 10 + 9; } };
struct D2 : E, F, G { short s; D2 () : s (4) { e = 2; g = 5; } virtual int f () { return e * 100 + g * 10 + s; } };
struct D3 : P { char c; D3 () : c (8) { a = 1; b = 2; } virtual int f () { return a + b + c; } };
struct D4 : N { char c; D4 () : c (9) { trail = trail * 10 + 4; } virtual int f () { return a * 100 + b * 10 + c; } };
struct D5 : D { int x; D5 () : x (5) {} int f () override { return D::f () * 10 + x; } };
#define OFF(o, m) (int) ((char *) &(o).m - (char *) &(o))
int main ()
{
  int p = (int) sizeof (void *);
  D *d = new D;
  E *e = d;
  D2 d2;
  D3 d3;
  D4 d4;
  D5 d5;
  E *e5 = &d5;
  D *b5 = &d5;
  printf ("%d %d %d %d %d %d\n", (char *) e - (char *) d == p, OFF (*d, e) == p, OFF (*d, d) == p + 4, d->f (), e->ge (), static_cast<D *> (e) == d);
  printf ("%d %d %d %d %d\n", OFF (d2, e) == p, (char *) static_cast<F *> (&d2) == (char *) &d2, OFF (d2, g) == p + 4, OFF (d2, s) == p + 6, d2.f ());
  printf ("%d %d %d\n", OFF (d3, c) == p + 8, (int) sizeof (D3) == (p == 8 ? 24 : 16), d3.f ());
  printf ("%d %d %d\n", OFF (d4, c) == p + 5, d4.f (), trail);
  printf ("%d %d %d %d\n", b5->f (), e5->ge (), (char *) e5 - (char *) &d5 == p, OFF (d5, x) == p + 8);
  trail = 0;
  delete d;
  printf ("%d\n", trail);
  return 0;
}
