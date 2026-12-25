// M1 (Q7): conversions, as the user chose them (1a, 2a, 3a): csema writes every implicit conversion out, a converting
// constructor as its call (a local's t / Fd int / 4) or as a class value (Num / 5), a conversion operator as a method
// call (a / operator bool / .), in conditions and as the operand of !, && and || and ?: too; at most one a value, C's
// own conversions before and after it; one ranks below C's own in overloading. A conversion operator is named operator
// and its type's words (operator bool, operator const char * pointer); explicit is a mark, first under the name
#include <stdio.h>

struct Fd {
  int fd;
  Fd (int f) : fd (f) { }                         // a converting constructor: an int becomes an Fd
  explicit Fd (const char *path) : fd (3) { }     // explicit: only Fd ("x"), never an implicit conversion
  operator bool () const { return fd >= 0; }      // a conversion operator: an Fd used as a bool
  explicit operator int () const { return fd; }   // explicit: only (int) f
};

struct Num {
  int v;
  Num (int k) : v (k) { }                         // the one constructor: Num's class value is Num / 5
  operator int () const { return v; }             // used by C's own operators: n + 1, int i = n, n += 2
};

struct Money {
  int c;
  Money (int k) : c (k) { }
};
Money operator+ (Money a, Money b) { return Money (a.c + b.c); }   // m + 5: operator+ (m, Money (5))

struct Name {
  const char *s;
  Name (const char *t) : s (t) { }
  operator const char * () const { return s; }    // operator const char * pointer
};

struct Cell {
  long w;
  operator long & ();                             // declared here, defined outside: operator long & reference
};
Cell::operator long & () { return w; }

struct P {
  int *p;
  P (int *q) : p (q) { }
  explicit operator bool () const { return p != 0; }   // still a condition's, !'s, &&'s, ||'s and ?:'s
};

struct Meters {
  int m;
  Meters (int a) : m (a) { }
};
struct Feet {
  int f;
  Feet (int a) : f (a) { }
  operator Meters () const { return Meters (f * 3 / 10); }   // a conversion to a class: operator Meters
};

int use_fd (Fd f) { return f.fd; }               // use_fd (5): Fd's variant Fd int builds the class value, Fd int / 5
int use_num (Num n) { return n.v; }               // use_num (5): the argument by Num (int)
int show (const Num &n) { return n.v * 2; }       // show (7): a temporary Num bound to the reference
Num make (int k) { return k; }                    // return k: Num (k)
int pick (long x) { return 1; }                   // pick (3): long, a standard conversion, beats Num's
int pick (Num x) { return 2; }
int more (int a, Num b) { return b.v; }           // more (1, 2): a user-defined conversion beats ...
int more (int a, ...) { return -1; }
int meters (Meters m) { return m.m; }
Fd gfd = 6;                                       // a global through one of overloaded constructors: gfd: / Fd int / 6
Fd gpath ("z");                                   // gpath: / Fd const char * pointer / z

int main ()
{
  Fd a = 4;                    // copy-initialization through Fd (int): a / Fd int / 4
  int n = use_num (5);         // the argument 5 becomes Num (5), a temporary
  if (a) n += 10;              // a.operator bool ()
  bool ok = a && n > 3;        // operator bool () inside &&
  int k = (int) a;             // the explicit operator int ()
  Fd b ("x");                  // the explicit constructor, called directly
  printf ("%d %d %d %d\n", n, ok, k, b.fd);
  printf ("%d %d\n", use_fd (5), use_fd (Fd ("y")));   // Fd int / 5, Fd const char * pointer / y
  printf ("%d %d\n", gfd.fd, gpath.fd);

  Fd neg = -1;
  printf ("%d %d %d\n", !neg, neg || a, neg ? 1 : 2);
  while (neg) neg.fd = -1;

  Num x = 7;
  int i = x;                   // x.operator int ()
  int j = x + 1;               // C's +: x.operator int () + 1
  double d = x;                // operator int, then int to double
  n += x;                      // n += x.operator int ()
  switch (x) { case 7: printf ("seven\n"); break; default: printf ("other\n"); }
  Money mo = 4;
  Money sum = mo + 5;          // operator+ (mo, Money / 5)
  printf ("%d %d %.1f %d %d\n", i, j, d, n, sum.c);
  printf ("%d %d %d %d %d\n", show (7), make (8).v, pick (3), more (1, 2), use_num (x * 3));

  Name nm ("conv");
  puts (nm);                   // nm.operator const char * ()
  const char *s = nm;
  printf ("%s %c\n", s, *nm);
  Cell ce;
  ce.w = 6;
  long l = ce;                 // ce.operator long & (), then the long it names
  printf ("%ld\n", l + 1);

  int z = 5;
  P p (&z), q (0);
  if (p) printf ("p\n");
  if (!q) printf ("!q\n");
  printf ("%d %d %d\n", p && q, p || q, q ? 1 : 0);

  Feet ft (100);
  Meters m = ft;               // ft.operator Meters ()
  printf ("%d %d\n", m.m, meters (ft));
  return 0;
}
