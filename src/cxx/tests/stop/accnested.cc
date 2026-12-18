// stops: not yet: a class or enum inside a class with access labels or friends (question 16)
// a class inside a class with access (question 16): csema stops at it, not yet; g++ refuses the program for its last line (A has no member k)
class A { struct B { int k; }; public: int get () const { return 1; } };
int main () { A a; return a.k; }
