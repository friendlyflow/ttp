// stops: 'Counter::n' is inaccessible within this context
// a private base's field named on the derived class's object outside it (a class's base is private by default): g++ refuses it
struct Counter { int n = 0; void add () { n++; } int get () const { return n; } };
class Stack : Counter { public: void push () { add (); } };
int main () { Stack s; return s.n; }
