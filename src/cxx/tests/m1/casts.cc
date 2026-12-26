// C++'s casts by name (Q11, the user's (b), and "b b b" for the class casts): static_cast, const_cast,
// reinterpret_cast keep their names as words where C's cast stands; a functional cast int (d) is C's cast
#include <stdio.h>
#include <stddef.h>
struct Fd {
  int fd;
  Fd (int f) : fd (f) { }
  explicit operator int () const { return fd; }   // Q7: explicit, so only a cast calls it
};
enum Color { Red, Green = 4 };
struct Buf { int n; Buf (int k) : n (k) { } Buf (Buf &&o) : n (o.n) { o.n = 0; } };
static int g = static_cast<int> (2.75);
static long gl = static_cast<long> (Green);   // (a cast inside + in a global's value: ttpc fault, reported)
static int fdof (Fd f) { return f.fd; }
static int take (Buf &&b) { int k = b.n; b.n = 0; return k; }
static double half (int k) { return static_cast<double> (k) / 2; }
int main ()
{
  double d = 3.75;
  int i = static_cast<int> (d);                    // 3: a conversion C has, as (int) d
  Color c = static_cast<Color> (4);                // int to enum
  void *v = &i;
  int *pi = static_cast<int *> (v);                // void * to int *
  const char *s = "abc";
  char *w = const_cast<char *> (s);                // const taken away: no code
  unsigned long u = reinterpret_cast<unsigned long> (pi);   // an address as a number
  int *back = reinterpret_cast<int *> (u);
  Fd f = static_cast<Fd> (7);                      // 1b: a class value, Fd (7)
  int n = static_cast<int> (f);                    // 2b: f's explicit operator int
  int m = int (d) + (int) d;                       // a functional cast and C's cast
  Buf a (5);
  Buf b = static_cast<Buf &&> (a);                 // 3b: what std::move (a) is
  printf ("%d %d %d %c %d %d %d %d %d %d\n", i, c, *pi, w[1], *back == i, f.fd, n, m, a.n, b.n);
  // more: values, bool, void, functional casts of keywords and typedefs, arguments, globals
  unsigned char uc = static_cast<unsigned char> (300);
  signed char sc = static_cast<signed char> (200);
  bool bp = static_cast<bool> (pi), bz = static_cast<bool> (0.0);
  static_cast<void> (bz);
  long lc = static_cast<long> (c) * 3;
  size_t sz = size_t (i) + unsigned (2) + long (c);
  double dd = double (7) / 2;
  const int *cpi = const_cast<const int *> (pi);
  int x = 0x01020304;
  unsigned char *bytes = reinterpret_cast<unsigned char *> (&x);
  long sl = static_cast<int> (f) + static_cast<int> (static_cast<double> (9) / 2);
  printf ("%d %d %d %d %ld %zu %.1f %d %d %ld %.1f %d %ld\n", uc, sc, bp, bz, lc, sz, dd, *cpi, bytes[0], sl, half (5), g, gl);
  int t = take (static_cast<Buf &&> (b));
  printf ("%d %d %d\n", fdof (static_cast<Fd> (9)), t, b.n);
  return 0;
}
