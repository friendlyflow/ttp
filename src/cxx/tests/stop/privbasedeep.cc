// stops: 'Counter::n' is private within this context
// a member of a private base named in a class derived from the class that has it: g++ refuses it (as csema's message)
struct Counter { int n = 0; void add () { n++; } int get () const { return n; } };
class Stack : private Counter { public: void push () { add (); } };
struct V : Stack { int h () { return n; } };
int main () { V v; return v.h (); }
