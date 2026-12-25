// M1 (Q8, step C): a class with copy members taken by value is a class value its copy or move constructor builds in the
// caller (take / (Buf const Buf & reference / a & address)); the caller destroys it at the end of the full expression.
// ttpc passes a class that is not trivially copyable (Buf: copy, move, destructor; Small: a destructor only) by the
// address of that temporary and returns it in memory, as g++ and the Itanium C++ ABI do; keep moves out of its parameter.
#include <stdio.h>
extern "C" { void *malloc (unsigned long); void free (void *); }
int cp = 0, mv = 0, dt = 0;
struct Buf {
  char *p;
  int n;
  Buf (int k) : p ((char *) malloc (k)), n (k) { }
  Buf (const Buf &o) : p ((char *) malloc (o.n)), n (o.n) { cp++; }
  Buf (Buf &&o) : p (o.p), n (o.n) { o.p = 0; o.n = 0; mv++; }
  ~Buf () { free (p); dt++; }
};
struct Small { int v; ~Small () { dt += 100; } Small (int k) : v (k) { } Small (const Small &o) : v (o.v + 1) { } };
int take (Buf b) { return b.n; }
int keep (Buf b) { Buf mine ((Buf &&) b); return mine.n + b.n; }   // moves out of its parameter
Buf give (int k) { return Buf (k); }
Small mks (int k) { return Small (k); }
int sv (Small s) { return s.v; }
int main ()
{
  Buf a (3);
  int r = take (a) + take (give (4)) + keep (a) + keep ((Buf &&) a);
  Small s (7);
  int q = sv (s) + sv (mks (9)) + mks (2).v;
  printf ("%d %d %d %d %d %d\n", r, q, a.n, cp, mv, dt);
  return 0;
}
