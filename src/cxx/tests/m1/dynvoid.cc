// dynvoid: dynamic_cast<void *>: the most derived object's address, by the vtable's offset to top (batch 4 item 3)
#include <stdio.h>
struct A { virtual ~A () {} int a = 1; };
struct B : A { int b = 2; };
int main ()
{
  B b; A *p = &b;
  void *w = dynamic_cast<void *> (p);
  B *q = dynamic_cast<B *> (p);
  const char *n = "B";
  printf ("%d %d %s\n", w == (void *) &b, q == &b, n);
  return 0;
}
