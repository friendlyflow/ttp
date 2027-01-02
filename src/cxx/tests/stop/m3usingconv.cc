// stops, not yet: using a conversion operator
struct B { int v; operator int () const { return v; } };
struct D : B { using B::operator int; };
int main () { D d; d.v = 0; return d; }
