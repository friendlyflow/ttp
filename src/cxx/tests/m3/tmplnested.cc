// tmplnested: a class nested in a class template, one for each instance (Box<int>::Part, Box<long>::Part), named from
// outside by the instance's name and inside by its own (M3 step 3)
#include <stdio.h>
template <typename T> struct Box { struct Part { T v; T twice () const { return v + v; } }; Part p; T get () const { return p.twice (); } };
int main ()
{
  Box<int>::Part q;
  Box<long> b;
  q.v = 3;
  b.p.v = 20;
  printf ("%d %ld %d\n", q.twice (), b.get (), (int) sizeof (Box<long>::Part));
  return 0;
}
