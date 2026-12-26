// stops: use of a variable before deduction of auto
// auto x = x + 1: x's own value names it: g++ stops (use of 'x' before deduction of 'auto')
int x = 3;
int main () { auto x = x + 1; return x; }
