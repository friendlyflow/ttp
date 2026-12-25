// stops: an assignment of an object whose class declares a move constructor or move assignment and no copy assignment
// A class that declares a move assignment (a trivial = default, never written) has its copy assignment deleted
struct M { int v; M (int k) : v (k) { } M &operator= (M &&) = default; };
int main () { M a (1), b (2); b = a; return b.v; }
