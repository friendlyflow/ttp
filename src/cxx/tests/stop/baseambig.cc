// stops: is ambiguous
// a member two bases have, named through the class: g++ stops (request for member 'id' is ambiguous)
struct A { int id; };
struct B { int id; };
struct C : A, B { int z; };
int main () { C c; c.id = 1; return c.id; }
