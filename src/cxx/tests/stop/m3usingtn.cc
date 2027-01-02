// stops, not yet: using typename
struct B { typedef int count; };
struct D : B { using typename B::count; count c; };
int main () { D d; d.c = 0; return d.c; }
