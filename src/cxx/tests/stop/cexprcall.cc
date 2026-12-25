// stops: the value of a constexpr variable that is no constant
// a constexpr variable's value from a function that is not constexpr: g++ stops (call to non-'constexpr' function)
int twice (int x) { return 2 * x; }
constexpr int N = twice (2);
int main () { return N; }
