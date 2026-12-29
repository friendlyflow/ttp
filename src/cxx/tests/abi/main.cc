// The main side of the C++ ABI test (ttpc's, by csema; g++'s for the reference): calls of the g++ side's
// functions (abi/gxx.cc) and the callees it calls, with classes not trivially copyable by value (abi.h)
#include <stdio.h>
#include "abi.h"
#ifndef ABI_REF
#include "members.h"   // (g++'s reference program has gxx.cc's, -DABI_REF)
#endif
int n_copies = 0, n_moves = 0, n_dtors = 0;
int t_take (Buf b) { return b.n + b.id; }
int t_keep (Buf b) { Buf mine ((Buf &&) b); return mine.n * 10 + b.n; }
Buf t_give (int k) { return Buf (k); }
Small t_small (int k) { return Small (k); }
int t_sv (Small s) { return s.v; }
int t_pt (Pt p) { return p.x * 100 + p.y; }
int t_many (long a, long b, long c, long d, long e, long f, long g, long h, Buf x, Small y)
{ return (int) (a + b + c + d + e + f + g + h) + x.n * 1000 + y.v * 100000; }
int t_dval (Der d) { return d.sum () * 2; }
float t_fder (FDer f) { return f.x + f.y * 10; }
FDer t_mkf (float a, float b) { FDer f; f.x = a; f.y = b; return f; }
int t_nder (NDer n) { return n.k * 10000 + n.m * 1000; }
// VBase's and VDer's members: this side's only (in g++'s reference program too), so their vtables are csema's
VBase::VBase (int v) : k (v) { }
int VBase::f () const { return k; }
int VBase::g (int x) const { return k * x; }
VDer::VDer (int v) : VBase (v), m (v + 1) { }
int VDer::f () const { return m * 10; }
int VDer::h () const { return k + m; }
// the main side's layout, as g_layout's
static long long layout (void)
{
  Der d (1);
  PodD q;
  long long r = sizeof (Base);
  r = r * 100 + sizeof (Der);
  r = r * 100 + ((char *) &d.d - (char *) &d);
  r = r * 100 + ((char *) &d.s - (char *) &d);
  r = r * 100 + sizeof (PodD);
  r = r * 100 + ((char *) &q.d - (char *) &q);
  r = r * 100 + sizeof (WithE);
  return r * 100 + sizeof (FDer);
}
int main ()
{
  // g++'s functions are asm functions in ff, called by name as returning a long: called through pointers of their types
  int (*take) (Buf) = g_take, (*keep) (Buf) = g_keep, (*sv) (Small) = g_sv, (*pt) (Pt) = g_pt, (*calls) (void) = g_calls;
  Buf (*give) (int) = g_give;
  Small (*small) (int) = g_small;
  int (*many) (long, long, long, long, long, long, long, long, Buf, Small) = g_many;
  int (*der) (Der *) = g_der, (*base) (const Base &) = g_base, (*dval) (Der) = g_dval, (*podd) (PodD *) = g_podd;
  int (*withe) (WithE) = g_withe;
  float (*fder) (FDer) = g_fder;
  long long (*glayout) (void) = g_layout;
  FDer (*mkf) (float, float) = g_mkf;
  int (*nder) (NDer) = g_nder;
  int (*vcall) (const VBase *) = g_vcall, (*vder) (VDer *) = g_vder, (*vref) (const VBase &) = g_vref;
  Buf a (3);
  Small s (5);
  Pt p = { 7, 8 };
  printf ("take %d\n", take (a));
  int k = keep ((Buf &&) a);              // (each call in a statement of its own: g++ and ttpc order arguments apart)
  printf ("keep %d a %d\n", k, a.n);
  printf ("give %d\n", give (4).n);
  printf ("small %d\n", small (6).v);
  printf ("sv %d\n", sv (s));
  printf ("pt %d\n", pt (p));
  printf ("many %d\n", many (1, 2, 3, 4, 5, 6, 7, 8, Buf (9), Small (2)));
  printf ("counts %d %d %d\n", n_copies, n_moves, n_dtors);
  k = calls ();
  printf ("calls %d\n", k);
  printf ("counts %d %d %d\n", n_copies, n_moves, n_dtors);
  Der dd (7);
  PodD pq;
  pq.a = 4; pq.b = 5; pq.d = 6;
  WithE we;
  we.v = 11;
  FDer ff;
  ff.x = 1.5f; ff.y = 2.0f;
  printf ("der %d\n", der (&dd));
  printf ("base %d\n", base (dd));
  printf ("dval %d\n", dval (dd));
  printf ("podd %d\n", podd (&pq));
  printf ("withe %d\n", withe (we));
  printf ("fder %d\n", (int) fder (ff));
  FDer mf = mkf (3.0f, 4.0f);
  printf ("mkf %d %d\n", (int) mf.x, (int) mf.y);
  {
    NDer nd (3);
    int v = nder (nd);
    printf ("nder %d counts %d %d %d\n", v, n_copies, n_moves, n_dtors);
  }
  printf ("counts %d %d %d\n", n_copies, n_moves, n_dtors);
  printf ("layout %lld %lld\n", glayout (), layout ());
  {
    VBase vb (5);
    VDer vd (6);
    printf ("vcall %d %d\n", vcall (&vb), vcall (&vd));
    printf ("vder %d\n", vder (&vd));
    printf ("vref %d %d\n", vref (vb), vref (vd));
  }
  return 0;
}
