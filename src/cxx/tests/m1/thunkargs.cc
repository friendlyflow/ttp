// Q21's thunks pass the arguments on unchanged: a class by value (a copy constructor and a destructor: the caller's
// temporary, by its address) reaches the override as the caller's object, not a copy; a class result is built in the
// caller's place, through the thunk; counted as g++'s
#include <stdio.h>
static const void *made, *seen;
static int copies, dtors, built;
struct Arg {
  int v;
  Arg (int x) : v (x) {}
  Arg (const Arg &o) : v (o.v) { copies++; made = this; }
  ~Arg () { dtors++; }
};
struct Res {
  long a, b, c;
  Res (long x, long y) : a (x), b (y), c (x + y) { built++; made = this; }
  Res (const Res &o) : a (o.a), b (o.b), c (o.c) { copies++; }
  ~Res () { dtors++; }
};
struct Left {
  int l;
  Left () : l (1) {}
  virtual ~Left () {}
  virtual int lv () { return l; }
};
struct Right {
  long r;
  Right () : r (2) {}
  virtual ~Right () {}
  virtual int put (Arg a, int k) { return a.v + k; }
  virtual Res res (int k) { return Res (k, r); }
  virtual int many (int a, long b, double c, char d, short e, long f, int g, long h, int i) { return a; }
};
struct Both : Left, Right {
  int z;
  Both () : z (3) {}
  int put (Arg a, int k) override { seen = &a; return a.v * 10 + k + z; }
  Res res (int k) override { return Res (k, z); }
  int many (int a, long b, double c, char d, short e, long f, int g, long h, int i) override
  { return a + (int) b + (int) c + d + e + (int) f + g + (int) h + i + z; }
};
int main ()
{
  Both o;
  Right *p = &o;
  Arg x (4);
  int t = p->put (x, 5);
  int same = made == seen;
  int c1 = copies, d1 = dtors;
  Res q = p->res (6);
  printf ("%d %d %d %d %d %d %ld %ld %ld %d %d\n", t, same, c1, d1, built, made == &q, q.a, q.b, q.c, copies, dtors);
  printf ("%d\n", p->many (1, 2, 3.5, 4, 5, 6, 7, 8, 9));
  return 0;
}
