// C++'s static members (Q13 (b)): under the struct, marked static; data among the fields with its value, bare inside
// the class's methods, full name outside; a.f () is S::f, a not passed
#include <stdio.h>
namespace io {
struct Tab {
  static int n;
  static int tab[4];
  static const int width = 3;
  static inline long total = 100;
  int k;
  Tab (int v) : k (v) { n++; total += v; tab[n % 4] = v; }
  static int at (int i) { return tab[i]; }
  static int at (int i, int j) { return tab[i] + tab[j]; }
  static int sum (int from = 0) { int s = 0; for (int i = from; i < 4; i++) s += at (i); return s; }
  static int &count () { return n; }
  int shadow () const { int n = 7; return n * 100 + io::Tab::n * 10 + width; }
  long mix () const { count () += 1; return k + total + at (1, 2); }
};
int Tab::n;
int Tab::tab[4] = { 1, 2, 3, 4 };
}
struct Ctr {
  static unsigned made, gone;
  static void note (int d) { if (d > 0) made += d; else gone -= d; }
  static unsigned alive () { return made - gone; }
};
unsigned Ctr::made = 0, Ctr::gone = 0;
static int twice (int (*f) (int), int x) { return f (f (x)); }
static int inc (int x) { return x + 1; }
int main ()
{
  io::Tab a (5), b (6);
  io::Tab *p = &b;
  int (*f1) (int) = io::Tab::at;
  int *np = &io::Tab::n;
  printf ("%d %d %d %ld\n", io::Tab::n, a.at (0), p->at (1, 2), io::Tab::total);
  printf ("%d %d %d %d\n", io::Tab::sum (), io::Tab::sum (2), f1 (3), *np);
  io::Tab::count () = 10;
  int sh = a.shadow ();
  long mx = b.mix ();                                 // (before n is read: an argument's order is the target's)
  printf ("%d %ld %d %d\n", sh, mx, io::Tab::n, io::Tab::width);
  Ctr::note (3);
  Ctr::note (-1);
  Ctr c;
  c.note (2);
  printf ("%u %u %u %d\n", Ctr::made, Ctr::gone, c.alive (), twice (inc, Ctr::alive ()));
  return 0;
}
