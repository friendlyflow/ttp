// stops: dynamic_cast to what is no address nor reference
// (g++: target is not pointer or reference)
struct B { virtual ~B () {} };
struct D : B {};
int main () { D d; B *p = &d; long x = dynamic_cast<long> (p); return (int) x; }
