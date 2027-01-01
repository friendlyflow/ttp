// the constructor C++ makes without parameters is deleted where a field's class has no constructor taking no
// arguments (Buf (int) only): a class of that kind, used through an address, as the C++ runtime's type_infos are
#include <stdio.h>
#include <stdlib.h>

struct Buf { Buf (int n) : v (n) { } int v; };
struct T { Buf b; int k; virtual int get () const { return b.v + k; } };
struct U : T { int get () const override { return b.v * k; } };
static int use (const T *t) { return t->get (); }
int main ()
{
  T *t = static_cast<T *> (malloc (sizeof (T)));
  t->b = Buf (5);
  t->k = 2;
  int r = t->b.v + t->k;
  printf ("%d\n", r);
  free (t);
  return r;
}
