// stops: a copy of an object whose class declares a move constructor or move assignment and no copy constructor
// A return of a global is its copy (only a local or a parameter is moved), deleted here
struct M { int v; M (M &&) = default; M (int k) : v (k) { } };
M g (1);
M get () { return g; }
int main () { return get ().v; }
