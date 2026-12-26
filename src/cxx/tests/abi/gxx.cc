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
