// stops, no link: K::f is declared, reached, and defined in no unit
// (nodefunit/b.cc has K too; neither defines f: csema left it out, ttpc stopped on an unknown name)
struct K { int a; int f (); int g () { return a; } };
int main () { K k; k.a = 3; return k.g () + k.f (); }
