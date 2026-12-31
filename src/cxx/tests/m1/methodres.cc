// a method's class result is built in the caller's place, as a call by name's (cxxnrv): through the vtable, called directly,
// and returned on from another function (C++17's guaranteed elision; g++ prints 1 1 1)
#include <stdio.h>
static const void *made;
struct Res {
  long a, b, c;
  Res (long x, long y) : a (x), b (y), c (x + y) { made = this; }
  Res (const Res &o) : a (o.a), b (o.b), c (o.c) {}
  ~Res () {}
};
struct Right {
  long r;
  Right () : r (2) {}
  virtual ~Right () {}
  virtual Res res (int k) { return Res (k, r); }
  Res plain (int k) { return Res (k, r); }
};
static Res outer (Right *p) { return p->plain (3); }
int main ()
{
  Right o;
  Right *p = &o;
  Res q1 = p->res (6);
  int a1 = made == &q1;
  Res q2 = p->plain (6);
  int a2 = made == &q2;
  Res q3 = outer (p);
  int a3 = made == &q3;
  printf ("%d %d %d\n", a1, a2, a3);
  return 0;
}
