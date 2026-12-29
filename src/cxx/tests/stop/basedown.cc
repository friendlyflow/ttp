// stops: invalid conversion
// a base's address to its derived class's without a cast (the way down): g++ stops (invalid conversion from 'A*' to 'B*')
struct A { int x; };
struct B : A { int y; };
int main () { B b; A *p = &b; B *q = p; return q->y; }
