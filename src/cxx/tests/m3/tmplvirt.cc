// tmplvirt: instances with virtual methods and a static data member in two units, a derived instance (Sq<int> :
// Shape<int>): one class, vtable and type_info of each, g++'s type_info names (M3 step 3)
#include <stdio.h>
#include <typeinfo>
#include "tmplvirt.h"
int other (int);
int main ()
{
  Sq<int> s (3);
  Shape<int> *p = &s;
  int a = p->area ();
  int o = other (4);
  printf ("%d %d %d %s\n", a, o, Shape<int>::made, typeid (*p).name ());
  return 0;
}
