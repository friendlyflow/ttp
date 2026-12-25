// stops: the value of a constexpr variable that is no constant
// a constexpr variable's value from a variable: g++ stops (the value of 'g' is not usable in a constant expression)
int g = 2;
constexpr int N = g * 2;
int main () { return N; }
