// stops: 'Counter::add' is inaccessible within this context
// a private base's method called on the derived class's object outside it: g++ refuses it (as csema's message)
struct Counter { int n = 0; void add () { n++; } int get () const { return n; } };
class Stack : private Counter { public: void push () { add (); } };
int main () { Stack s; s.add (); return 0; }
