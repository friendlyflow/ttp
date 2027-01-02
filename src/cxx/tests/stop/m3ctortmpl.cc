// stops, not yet: a constructor template
struct A { int v; template <typename T> A (T x) : v ((int) x * 2) {} };
int main () { A a (3.5); return a.v - 7; }
