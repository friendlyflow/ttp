// a struct and an enum declared alone inside a class declare no member (g++'s size): not C's anonymous member (Q15, a bug of Q1..Q14)
#include <stdio.h>
struct List {
  struct Link { int v; int w; int get () const { return v + w; } };
  enum Kind { small, big };
  union { int raw; float f; };                 // an anonymous union: a member, as in C
  int count;
  Kind kind;
  Link first;
  int sum () const { return first.get () + count; }
};
int main ()
{
  List l;
  l.first.v = 3;
  l.first.w = 4;
  l.count = 2;
  l.kind = l.kind;
  l.raw = 5;
  printf ("%d %d %zu\n", l.sum (), l.raw, sizeof (List));
  return 0;
}
