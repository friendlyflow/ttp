// virtunits: three units, main first (this one), then the key function's (virtunits/shape.cc: ~Shape, Shape::area), then the
// derived class's (virtunits/square.cc): Shape's vptr and slots from the units that define its virtuals
#include <stdio.h>
#include "virtunits/virt.h"
int main ()
{
  Shape *a = make (3), *b = make (0);
  printf ("%d %d %d %d %d %d\n", a->area (), a->sides (), b->area (), b->sides (), a->id, (int) (sizeof (Shape) > sizeof (int)));
  delete a;
  delete b;
  printf ("%d\n", gone);
  return 0;
}
