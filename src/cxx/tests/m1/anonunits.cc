// anonunits: a class of an unnamed namespace in each unit, of one name, with other fields and methods: two classes,
// each with its own methods (csema gave the second the first's)
#include <stdio.h>
namespace { struct W { int v; int get () const { return v; } }; }
int fb ();
int main () { W w { 3 }; printf ("%d %d %d\n", w.get (), fb (), (int) sizeof (W)); return 0; }
