// stops: the value of a constexpr variable that is no constant
// a constexpr object built by a constructor that is not constexpr: g++ stops (call to non-'constexpr' function)
struct S { int a; S (int k) : a (k) {} };
constexpr S s (3);
int main () { return s.a; }
