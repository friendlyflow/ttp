// localunits: anonunits' with classes of a function (main's and fb's of localunits/b.cc)
#include <stdio.h>
int fb ();
int main () { struct L { int x; int get () const { return x; } }; L l { 4 }; printf ("%d %d %d\n", l.get (), fb (), (int) sizeof (L)); return 0; }
