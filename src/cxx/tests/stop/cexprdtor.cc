// stops: a constexpr object of a class with a destructor
// a class with a destructor is no literal type: g++ stops (the type 'const D' of constexpr variable 'd' is not literal)
struct D { int v; constexpr D (int k) : v (k) {} ~D () {} };
constexpr D d (3);
int main () { return d.v; }
