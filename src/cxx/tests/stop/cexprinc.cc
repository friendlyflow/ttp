// stops: increment of read-only variable 'k'
// ++ of a constexpr local: g++ stops (increment of read-only variable 'k')
int main () { constexpr int k = 1; k++; return k; }
