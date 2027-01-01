struct K { int a; int f (); int g () { return a; } };
int other () { K k; k.a = 1; return k.g (); }
