#include "../tmplunits.h"
int other (int x) { Box<int> c (x); Box<long> d (x); return c.twice () + (int) d.get (); }
