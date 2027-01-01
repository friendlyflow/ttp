// unitsdecl: the declaring unit first (this one), the defining unit second (unitsdecl/def.cc): the class is this unit's,
// its members' bodies the other's (csema wrote the class without them)
#include <stdio.h>
#include "unitsdecl/units.h"
int use_here ();
int main ()
{
  int h = use_here ();
  {
    Counter c (10);
    c.add (4);
    printf ("%d %d %d %d %d\n", h, c.n, c.twice (), c.thrice (), (int) sizeof (Counter));
  }
  printf ("%d %d\n", Counter::total (), dropped);
  return Counter::made;
}
