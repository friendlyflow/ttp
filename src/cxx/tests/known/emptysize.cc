// known difference (2027-01-01, the master's: closed before RTTI's READY): a C++ class without fields is 1 byte as a
// whole object (Itanium: sizeof 1, data size 0), ttpc makes it 0 bytes, so two temporaries share one address, a field
// of it takes none and an array of them none (as a base it takes none in both: T is 4); g++ 0 1 3 8 4 2, ttpc 1 0 0 4 4 2
#include <stdio.h>
struct del { void operator() (int *p) const { *p = *p + 1; } };
struct S { del d; int x; };
struct T : del { int y; };
static int same (const del &a, const del &b) { return &a == &b; }
int main ()
{
  del a[3];
  printf ("%d %d %d %d %d %d\n", same (del (), del ()), (int) sizeof (del), (int) sizeof (a), (int) sizeof (S), (int) sizeof (T), (int) ((char *) &a[2] - (char *) &a[0]));
  return 0;
}
