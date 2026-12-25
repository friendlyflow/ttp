// stops: a copy of an object whose class declares a move constructor or move assignment and no copy constructor
// W's copy constructor is deleted as its field's is: W taken by value from an object
struct M { int v; M (M &&) = default; M (int k) : v (k) { } };
struct W { M m; int z; W (int k) : m (k), z (k) { } };
int take (W w) { return w.z; }
int main () { W a (2); return take (a); }
