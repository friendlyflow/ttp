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
int main ()
{
  // g++'s functions are asm functions in ff, called by name as returning a long: called through pointers of their types
  int (*take) (Buf) = g_take, (*keep) (Buf) = g_keep, (*sv) (Small) = g_sv, (*pt) (Pt) = g_pt, (*calls) (void) = g_calls;
  Buf (*give) (int) = g_give;
  Small (*small) (int) = g_small;
  int (*many) (long, long, long, long, long, long, long, long, Buf, Small) = g_many;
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
  return 0;
}
