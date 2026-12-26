// M1 (Q5, the master's rule of 2026-12-11): the overloads of a name are its declarations in one scope. A static is its
// unit's: alone there it keeps its plain name, even where glibc's tree has a function of that name (plus, index: named
// with the unit, as a C static is); a static with others of its name in its unit has its types (sq int, sq double);
// a C function declared in the unit (puts, extern "C" in stdio.h) and a C++ one of its name are overloads (puts int)
#include <stdio.h>

static int plus (int a, int b) { return a + b; }
static int index (int k) { return k * 3; }
static int sq (int k) { return k * k; }
static double sq (double d) { return d * d; }
static int puts (int k) { printf ("puts %d\n", k); return k; }
int triple (int k) { return k * 3; }

int main ()
{
  printf ("plus %d, index %d, sq %d %d, triple %d\n", plus (2, 3), index (4), sq (5), (int) sq (1.5), triple (7));
  puts (8);
  puts ("C's puts");
  return 0;
}
