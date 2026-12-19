// stops: static assertion failed: N is 10
// a static_assert whose condition is false: g++ stops (static assertion failed: N is 10)
constexpr int sq (int x) { return x * x; }
constexpr int N = sq (3);
static_assert (N == 10, "N is 10");
int main () { return N; }
