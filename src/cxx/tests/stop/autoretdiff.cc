// stops: inconsistent deduction for auto return type
// returns of different types where the result is auto: g++ stops (inconsistent deduction for auto return type: 'int' and then 'double')
auto half (int x) { if (x > 0) return x / 2; return 0.5; }
int main () { return (int) half (4); }
