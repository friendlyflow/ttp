// M1 (Q1): methods, this, bare members, calls on an object and through an address,
// a method defined outside its struct, const methods
#include <stdio.h>

struct S {
  int n;
  int get () const { return n; }
  void add (int k);
  int twice () { return get () * 2; }
  S *me () { return this; }
  void reset () { }
  int shadow (int n) { return n + this->n; }
};
void S::add (int k) { n += k; }

static int use (S s, S *p)
{
  s.add (1);
  p->add (2);
  return s.get () + p->twice ();
}

int main ()
{
  S a = { 10 }, b = { 20 };
  int r = use (a, &b);
  printf ("use %d, a.n %d, b.n %d\n", r, a.n, b.n);
  printf ("me %d, shadow %d\n", a.me () == &a, b.shadow (1));
  b.reset ();
  return r & 0x7f;
}
