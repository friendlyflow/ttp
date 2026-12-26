// A class of static methods alone, never an object's type: its methods are written under it all the same (Q13).
#include <stdio.h>
struct Count { int n; int step; };
struct Audit {
  static int total (const Count &c) { return c.n + c.step; }
  static int twice (int v) { return v * 2; }
};
int main ()
{
  Count c = { 10, 2 };
  int (*f) (int) = Audit::twice;
  printf ("%d %d %d\n", Audit::total (c), f (4), Audit::twice (Audit::total (c)));
  return 0;    // g++: 12 8 24
}
