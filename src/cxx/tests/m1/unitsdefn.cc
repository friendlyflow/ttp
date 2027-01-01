// unitsdefn: the defining unit first (this one), the declaring unit second (unitsdefn/main.cc): unitsdecl's units the other
// way around
#include "unitsdefn/units.h"
int Counter::made = 0;
int dropped = 0;
Counter::Counter (int start) : n (start) { made++; }
Counter::~Counter () { dropped++; }
int Counter::add (int k) { n += k; return n; }
int Counter::total () { return made * 100 + dropped; }
int use_here () { Counter c (5); return c.add (1) + c.twice () + c.thrice (); }
