// tmplunits: one instance used in two units, Box<int>, a method made in each (get in this one, twice, defined outside its
// class, in the other): one class of both (M3 step 3)
#include <stdio.h>
#include "tmplunits.h"
int other (int);
int main () { Box<int> b (3); printf ("%d %d %d\n", b.get (), other (4), Box<int>::made); return 0; }
