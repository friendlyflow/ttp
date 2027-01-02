// tmplcut: two instances whose names are equal in their first 200 bytes and differ only at their ends, cut to names
// that differ by their hashes (the user's 5 (a)), in one unit and in two (M3 step 3)
#include <stdio.h>
#include "tmplcut.h"
int main ()
{
  QC c;
  QL l;
  c.d = 'x';
  l.d = 5;
  printf ("%d %d %d %d\n", c.tag (), l.tag (), (int) sizeof (QC) < (int) sizeof (QL), other (&c, &l));
  return 0;
}
