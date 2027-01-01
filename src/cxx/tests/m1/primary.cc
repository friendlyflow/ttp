// a primary base that is not first (Q22a (a)): the first dynamic base goes at 0, the bases before it after it, in
// their order; construction stays in the source's order; a later dynamic base keeps its own vtable group; calls,
// fields, conversions both ways and delete through each base, as g++'s
#include <stdio.h>
static int trail;
struct E { int e; E () : e (1) { trail = trail * 10 + 1; } int ge () const { return e; } };
struct F { };
struct G { char g; G () : g (7) { trail = trail * 10 + 7; } };
struct V { int v; V () : v (2) { trail = trail * 10 + 2; } virtual int f () { return v; } virtual ~V () { trail = trail * 10 + 8; } };
struct W { int w; W () : w (4) { trail = trail * 10 + 4; } virtual int h () { return w; } virtual ~W () {} };
struct D : E, V { int d; D () : d (3) { trail = trail * 10 + 3; } int f () override { return e * 100 + v * 10 + d; } };
struct M : F, G, E, V, W {
  int m;
  M () : m (5) { trail = trail * 10 + 5; }
  int f () override { return g * 1000 + e * 100 + v * 10 + m; }
  int h () override { return w * 10 + m; }
  ~M () override { trail = trail * 10 + 9; }
};
int main ()
{
  D x;
  V *pv = &x;
  E *pe = &x;
  int r1 = (char *) pv == (char *) &x, r2 = (char *) pe - (char *) &x == (int) (sizeof (void *) + sizeof (int));
  D *back = static_cast<D *> (pe);
  printf ("%d %d %d %d %d %d %d\n", r1, r2, pv->f (), pe->ge (), back == &x, (int) (sizeof (D) == sizeof (void *) + 3 * sizeof (int) + (sizeof (void *) - sizeof (int))), trail);
  trail = 0;
  M *q = new M;
  V *qv = q;
  W *qw = q;
  E *qe = q;
  G *qg = q;
  printf ("%d %d %d %d %d %d %d\n", (char *) qv == (char *) q, qv->f (), qw->h (), qe->ge (), qg->g, static_cast<M *> (qw) == q, trail);
  trail = 0;
  delete qv;
  printf ("%d\n", trail);
  return 0;
}
