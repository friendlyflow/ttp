// stops: a copy of an object whose class declares a move constructor or move assignment and no copy constructor
// A class that declares a move constructor (a trivial = default, never written) has its copy constructor deleted
struct M { int v; M (int k) : v (k) { } M (M &&) = default; };
int main () { M a (1); M b = a; return b.v; }
