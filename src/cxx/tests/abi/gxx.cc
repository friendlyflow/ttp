// The g++ side of the C++ ABI test: callees the main side calls, and calls of the main side's (g_calls)
#include "abi.h"
#include "members.h"
int g_take (Buf b) { return b.n + b.id; }
int g_keep (Buf b) { Buf mine ((Buf &&) b); return mine.n * 10 + b.n; }   // moves out of its parameter
Buf g_give (int k) { return Buf (k); }
Small g_small (int k) { Small s (k); return s; }
int g_sv (Small s) { return s.v; }
int g_pt (Pt p) { return p.x * 100 + p.y; }
int g_many (long a, long b, long c, long d, long e, long f, long g, long h, Buf x, Small y)
{ return (int) (a + b + c + d + e + f + g + h) + x.n * 1000 + y.v * 100000; }
int g_calls (void)
{
  Buf a (3);
  Small s (5);
  Pt p = { 7, 8 };
  int r = t_take (a);                        // a copy, its temporary destroyed here
  r = r * 7 + t_keep ((Buf &&) a);           // the callee moves out: a.n is 0 after
  r = r * 7 + t_give (4).n;
  r = r * 7 + t_small (6).v;
  r = r * 7 + t_sv (s);
  r = r * 7 + t_pt (p);
  r = r * 7 + t_many (1, 2, 3, 4, 5, 6, 7, 8, Buf (9), Small (2));
  return r * 7 + a.n;
}
int g_der (Der *p) { return p->sum () * 10 + p->get (); }
int g_base (const Base &b) { return b.i * 1000 + b.c; }
int g_dval (Der d) { return d.i + d.c + d.d + d.s + t_dval (d); }
int g_podd (PodD *p) { return p->a * 1000 + p->b * 10 + p->d; }
int g_withe (WithE w) { return w.v * 3; }
float g_fder (FDer f) { return f.x * 10 + f.y + t_fder (f); }
FDer g_mkf (float a, float b) { FDer f; f.x = a; f.y = b; FDer g = t_mkf (b, a); f.x += g.x * 100; return f; }
int g_nder (NDer n) { NDer c (5); return n.k * 100 + n.m + t_nder (c); }
// the layout as g++ has it: sizes and offsets in one number
long long g_layout (void)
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
// virtual calls of the main side's objects through its vtables: pointers, a reference, a method that calls virtually
int g_vcall (const VBase *p) { return p->f () * 1000 + p->g (3) * 10 + p->both () % 10; }
int g_vder (VDer *p) { return p->h () * 100 + p->f (); }
int g_vref (const VBase &b) { return b.both (); }
