// stops: 'Counter::n' is protected within this context
// a field a using-declaration made protected, named outside the classes derived from it: g++ refuses it (as csema's message)
struct Counter { int n = 0; void add () { n++; } int get () const { return n; } };
struct Loud : Counter { protected: using Counter::n; };
int main () { Loud l; return l.n; }
