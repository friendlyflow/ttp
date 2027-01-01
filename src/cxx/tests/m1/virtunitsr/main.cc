#include <stdio.h>
#include "virt.h"
int main ()
{
  Shape *a = make (3), *b = make (0);
  printf ("%d %d %d %d %d %d\n", a->area (), a->sides (), b->area (), b->sides (), a->id, (int) (sizeof (Shape) > sizeof (int)));
  delete a;
  delete b;
  printf ("%d\n", gone);
  return 0;
}
