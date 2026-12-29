// stops: invalid conversion
// a class's address to an unrelated class's: g++ stops (cannot convert 'A*' to 'B*' in initialization)
struct A { int x; };
struct B { int x; };
int main () { A a; A *p = &a; B *q = p; return q->x; }
