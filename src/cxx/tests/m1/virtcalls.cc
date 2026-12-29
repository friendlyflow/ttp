// M2 (Q19): more virtual calls: three levels, an out-of-line key function, final, a virtual call in the base's
// constructor (the base's function: the vptr is the base's there), parameters and a double result, a reference
// parameter, a virtual called by a method of the base through this
#include <stdio.h>
struct A {
  int k;
  A (int v);
  virtual int f () const;
  virtual int g (int x, int y) const { return x + y + k; }
  virtual double d (double x) const { return x / 2; }
  int viaThis () const { return f () * 10 + g (1, 2); }
};
static int seen;
A::A (int v) : k (v) { seen = f (); }
int A::f () const { return 1; }
struct B : A {
  B (int v) : A (v) { seen = seen * 10 + f (); }
  int f () const override { return 2; }
  double d (double x) const override { return x * 3; }
};
struct C : B {
  C (int v) : B (v) {}
  int f () const final { return 3; }
  int g (int x, int y) const override { return x * y * k; }
};
static int byref (const A &a) { return a.f () + a.g (2, 3); }
int main ()
{
  A a (1);
  int s1 = seen;
  B b (2);
  int s2 = seen;
  C c (4);
  int s3 = seen;
  A *v[] = { &a, &b, &c };
  int r = 0;
  for (int i = 0; i < 3; i++) r = r * 100 + v[i]->viaThis ();
  B &rb = c;
  printf ("%d %d %d %d %d %d %d %d\n", s1, s2, s3, r, byref (a), byref (c), rb.f (), rb.B::f ());
  printf ("%d %d %d\n", (int) v[0]->d (5), (int) v[1]->d (5), (int) v[2]->d (5));
  return 0;
}
