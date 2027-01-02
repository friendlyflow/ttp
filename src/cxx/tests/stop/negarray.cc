// stops: an array's size below 0
template <typename T, int N> struct Ring { T items[N]; };
int main () { Ring<short, -3> r; r.items[0] = 0; return r.items[0]; }
