// stops: a constexpr object whose constructor leaves a field without its value
// C++17: a constexpr constructor sets every field: g++ stops (member 'S::b' must be initialized by mem-initializer)
struct S { int a, b; constexpr S (int k) : a (k) {} };
constexpr S s (3);
int main () { return s.a; }
