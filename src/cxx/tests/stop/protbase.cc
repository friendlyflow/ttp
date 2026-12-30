// stops: 'Counter::get' is inaccessible within this context
// a protected base's public method called on the derived class's object outside the classes derived from it: g++ refuses it
struct Counter { int n = 0; void add () { n++; } int get () const { return n; } };
struct P : protected Counter { };
int main () { P p; return p.get (); }
