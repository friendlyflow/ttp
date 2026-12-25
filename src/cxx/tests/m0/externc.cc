// M0: extern "C" (a declaration, a block, extern "C++" inside one) in a
// C++ unit that is otherwise C: C's names, glibc's headers in C++ mode.
#include <stdio.h>

extern "C" int twice (int x);
extern "C" {
  int counter;
  static int bump (void) { return ++counter; }
  int twice (int x) { return 2 * x + bump () - counter; }
  extern "C++" int thrice (int x);
}
int thrice (int x) { return 3 * x; }
extern "C" typedef int unop (int);
static int apply (unop *f, int x) { return f (x); }

int main ()
{
  int s = 0;
  for (int i = 1; i <= 4; i++)
    s += apply (twice, i) + apply (thrice, i);
  printf ("s %d counter %d\n", s, counter);
  return s == 50 && counter == 4 ? 7 : 1;
}
