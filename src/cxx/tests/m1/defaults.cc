// C++'s default arguments (Q12, the user's (c) and q12b's (1)): a parameter's default stays in the definition after
// the word default, documentation only; every call writes all its arguments out, a left-out one as its default, read
// where the function is declared
#include <stdio.h>
static int counter = 0;
static int next_id () { return ++counter; }
static int scale (int v, int by = 10, int plus = 0) { return v * by + plus; }
static int tag (int id = next_id ()) { return id; }       // evaluated at each call that leaves it out
int area (int w, int h = 2);                              // a default in a declaration ...
int area (int w = 3, int h);                              // ... and one more in a later declaration of the same function
int area (int w, int h) { return w * h; }
struct Buf {
  int n;
  Buf (int k = 4) : n (k) { }                             // all of its parameters have defaults: Buf's default constructor
  int get (int extra = 1) const { return n + extra; }
  int add (int a, int b = 2);                             // declared with its default, defined outside
};
int Buf::add (int a, int b) { n += a * b; return n; }
namespace io {
  const int width = 8;
  static int pad (int k, int w = width) { return w - k; } // width is io::width, where pad is declared
}
static const int width = 100;
static int sum (const Buf &b = Buf (6), int k = 1) { return b.n + k; }   // a class value bound to a reference
static double half (double d = 3) { return d / 2; }       // an int converted to the parameter's type
static const char *name (const char *s = "none") { return s; }
static int pick (int a) { return a; }                     // overloads: a default counts as written
static int pick (double d, int k = 2) { return (int) d * k; }
struct Fd {
  int fd, flags;
  Fd (int f, int fl = 7) : fd (f), flags (fl) { }         // a converting constructor: one argument and a default
};
static int fdsum (Fd f) { return f.fd + f.flags; }
struct Adder {
  int base;
  int operator() (int a, int b = 100) const { return base + a + b; }
};
struct Pair { Buf a; Buf b; Pair () : b (9) { } };      // a's constructor by its defaults
Buf gb;                                                   // a global by its default constructor's defaults
int main ()
{
  Buf a;                                                  // Buf (4)
  Buf b (7);
  int x = scale (2) + scale (2, 3) + scale (2, 3, 1);     // 20 + 6 + 7
  int y = a.get () + b.get (2);                           // 5 + 9
  int t = tag () + tag (100);                             // 1 + 100
  int z = area () + area (5);                             // 6 + 10
  int (*fp) (int, int, int) = scale;                      // a pointer has no defaults: every argument is written
  printf ("%d %d %d %d %d %d\n", x, y, t, z, fp (1, 2, 3), counter);
  int u = io::pad (3) + io::pad (3, 5);                   // 5 + 2
  Buf *p = new Buf;                                       // Buf (4)
  int s = sum () + sum (b) + sum (Buf (1), 3);            // 7 + 8 + 4
  int a1 = b.add (1);                                     // 7 + 1 * 2
  int a2 = b.add (1, 5);                                  // 9 + 5
  printf ("%d %d %d %d %.1f %.1f %s %s\n", u, a1, a2, s, half (), half (5), name (), name ("x"));
  Adder ad = { 1 };
  Pair pr;
  int last = gb.n + p->n + tag ();                        // 4 + 4 + 2
  printf ("%d %d %d %d %d %d %d %d %d\n", pick (3), pick (2.5), pick (2.5, 3), fdsum (5), fdsum (Fd (5, 1)), ad (1), ad (1, 2),
          pr.a.n + pr.b.n, last);
  delete p;
  return 0;
}
