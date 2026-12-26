// stops: before deduction of 'auto'
// a function whose result is auto called before a return gives its type: g++ stops (use of 'auto count(int)' before deduction of 'auto')
auto count (int n) { if (n > 0) return count (n - 1) + 1; return 0; }
int main () { return count (3); }
