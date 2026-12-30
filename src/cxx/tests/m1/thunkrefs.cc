// a thunk with reference parameters and a reference result: the overrider's reference passed back as it is (the
// caller writes through it), a const method, and a parameter of the class's own type by reference
#include <stdio.h>
struct A { long a; A () : a (1) {} virtual ~A () {} };
struct B {
  int b;
  B () : b (2) {}
  virtual int &slot (int &k) { k++; return b; }
  virtual const int &peek () const { return b; }
  virtual int same (const B &o) const { return &o == this; }
};
struct C : A, B {
  int c[2];
  C () { c[0] = 10; c[1] = 20; }
  int &slot (int &k) override { k += 2; return c[k & 1]; }
  const int &peek () const override { return c[1]; }
  int same (const B &o) const override { return (const B *) this == &o ? 7 : 0; }
};
int main ()
{
  C o;
  B *p = &o;
  int k = 1;
  p->slot (k) = 99;
  const int &r = p->peek ();
  printf ("%d %d %d %d %d %d\n", k, o.c[0], o.c[1], r, &r == &o.c[1], p->same (*p));
  return 0;
}
