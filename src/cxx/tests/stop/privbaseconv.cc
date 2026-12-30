// stops: 'Counter' is an inaccessible base of 'Stack'
// the address of a private base taken outside the derived class: g++ refuses it (as csema's message)
struct Counter { int n = 0; void add () { n++; } int get () const { return n; } };
class Stack : private Counter { public: void push () { add (); } };
int main () { Stack s; Counter *c = &s; return c->n; }
