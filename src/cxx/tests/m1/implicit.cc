// M1 (Q8, step B): the members C++ makes, as the user chose them (2a, 3 y, 2026-12-14): csema writes each one that is used
// as an ordinary member under its class, member by member, marked implicit (Pair's copy and move constructors and
// assignments, Pair's and Wrap's destructors, Pt's and Wrap's constructors); = default the same, marked default (Dflt);
// = delete marked delete, its parameters and no body (Once), a call of it stops csema; the parameter of a copy or
// move member C++ makes is named other. A trivial = default member (the user's answer of 2026-12-14: its fields' copies,
// assignments or destructors all C's) is not written at all: Triv copies its bytes, t2: / Triv / t1 and t2 / = / t1
#include <stdio.h>
extern "C" { void *malloc (unsigned long); void free (void *); }
extern "C" { void *memcpy (void *, const void *, unsigned long); }
int log_[64], nlog = 0;
struct Buf {
  char *p;
  int n;
  Buf (int k) : p ((char *) malloc (k)), n (k) { log_[nlog++] = k; }
  Buf (const Buf &o) : p ((char *) malloc (o.n)), n (o.n) { memcpy (p, o.p, n); log_[nlog++] = 100 + n; }
  Buf (Buf &&o) : p (o.p), n (o.n) { o.p = 0; o.n = 0; log_[nlog++] = 200 + n; }
  Buf &operator= (const Buf &o) { if (this != &o) { free (p); p = (char *) malloc (o.n); n = o.n; memcpy (p, o.p, n); } log_[nlog++] = 300 + n; return *this; }
  Buf &operator= (Buf &&o) { free (p); p = o.p; n = o.n; o.p = 0; o.n = 0; log_[nlog++] = 400 + n; return *this; }
  ~Buf () { free (p); log_[nlog++] = 500 + n; }
};
struct Pair { Buf a, b; int k; Pair (int x) : a (x), b (x + 1), k (x * 10) { } };   // its copy, move, = and destructor C++'s
struct Pt { int x = 1, y = 2; };            // C++'s constructor without parameters
struct Wrap { Buf w = 7; int z; };          // C++'s constructor (w's initializer) and destructor
struct Dflt {
  Buf d;
  int v;
  Dflt (int k) : d (k), v (k) { }
  Dflt (const Dflt &) = default;            // C++'s copy constructor, asked for
  Dflt &operator= (const Dflt &) = default;
  ~Dflt () = default;
};
struct Triv {
  int x, y;
  Triv (int a) : x (a), y (a + 1) { }
  Triv (const Triv &) = default;            // trivial: not written
  Triv &operator= (const Triv &) = default; // trivial: not written
  ~Triv () = default;                       // trivial: not written
};
struct Mv {                                 // its copies deleted (tests/stop/move*.cc), its moves C's bytes
  int v;
  Mv (int k) : v (k) { }
  Mv (Mv &&) = default;                     // trivial: not written
  Mv &operator= (Mv &&) = default;          // trivial: not written
};
Mv mkmv (int k) { Mv m (k); return m; }     // a local returned by name: moved, no copy
struct Once {
  int v;
  Once (int k) : v (k) { }
  Once (const Once &) = delete;             // Once b = o; stops csema (and g++)
  Once &operator= (const Once &) = delete;
};
int twice (int k) { return 2 * k; }
int twice (double) = delete;                // twice (2.0) stops csema (and g++)
int main ()
{
  {
    Pair p (2), q = p;                      // q.a (p.a), q.b (p.b), q.k = p.k
    q = p;                                  // q.a = p.a, ...
    Pair r = (Pair &&) q;                   // Pair's move constructor: q's buffers move
    p = (Pair &&) r;                        // Pair's move assignment
    Pt t;
    Wrap w;
    Dflt d (4), e = d;
    e = d;
    Once o (twice (3));
    Mv m1 (30), m2 = (Mv &&) m1, m3 = mkmv (31);
    m3 = (Mv &&) m2;
    Triv t1 (8), t2 = t1;
    t1.x = 20;
    t2 = t1;
    printf ("%d %d %d %d %d %d %d %d %d %d %d %d\n", p.a.n, p.b.n, p.k, q.a.n, r.a.n, t.x + t.y, w.w.n, e.d.n, e.v, o.v, t2.x, t2.y + m3.v);
  }
  int i = 0;
  while (i < nlog) { printf ("%d ", log_[i]); i++; }
  printf ("\n");
  return 0;
}
