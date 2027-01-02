// stops, not yet: typename outside a template
struct S { typedef int t; };
int main () { typename S::t v = 0; return v; }
