// M1 (gap 6a of Q6): a field of a method's class result, its call's path going on in the same node (a / g / . / n,
// : / o / * pointer / . / g / . / n, : / this / * pointer / . / operator+ / ... / . / n), with temporaries destroyed
#include <stdio.h>

struct W {
  int n;
  W (int k) : n (k) { }
  ~W () { printf ("~W %d\n", n); }
  W operator+ (const W &o) const { return W (n + o.n); }
  W g () const { return W (n * 2); }
  W m (int k) const { return W (n + k); }
  int twice () const { return (*this + *this).n; }        // a field of an operator's result on *this
  int h (const W &o) const { return o.g ().n + 1; }        // of a method's result on a reference
  int h2 (const W &o) const { return o.m (5).n; }          // with an argument
  int own () const { return g ().n; }                      // of a bare method's result
};

int main ()
{
  W a (3);
  int x = a.g ().n;                                        // of a method's result on a local
  printf ("x %d\n", x);
  int t = a.twice ();
  printf ("twice %d\n", t);
  int h = a.h (a);
  printf ("h %d\n", h);
  int h2 = a.h2 (a);
  printf ("h2 %d\n", h2);
  int o = a.own ();
  printf ("own %d\n", o);
  W *p = &a;
  int y = p->m (1).n;                                      // through a pointer
  printf ("y %d\n", y);
  return 0;
}
