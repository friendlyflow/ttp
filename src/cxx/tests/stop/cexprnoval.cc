// stops: a constexpr variable without its value
// a constexpr variable needs its value: g++ stops (uninitialized 'const N')
constexpr int N;
int main () { return N; }
