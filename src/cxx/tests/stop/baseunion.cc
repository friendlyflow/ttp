// stops: a union
// a union as a base: g++ stops (derived union 'B' invalid / base type 'U' fails to be a struct or class type)
union U { int i; float f; };
struct B : U { int y; };
int main () { B b; return 0; }
