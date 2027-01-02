#include "../tmplvirt.h"
int other (int x) { Sq<int> s (x); Shape<int> &r = s; Shape<int>::made++; return r.area (); }
