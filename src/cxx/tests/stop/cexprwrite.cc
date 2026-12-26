// stops: assignment of read-only variable 'N'
// a write to a constexpr variable: g++ stops (assignment of read-only variable 'N')
constexpr int N = 4;
int main () { N = 5; return N; }
