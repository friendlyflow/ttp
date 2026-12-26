// stops: static assertion failed: Pair is 8 bytes
// a static_assert among a class's members, false: g++ stops
struct Pair { int a, b; static_assert (sizeof (int) == 8, "Pair is 8 bytes"); };
int main () { Pair p = { 1, 2 }; return p.a; }
