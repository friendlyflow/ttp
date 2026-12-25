// stops: 'C::n' is private within this context
// a private field named outside its class: g++ refuses it ('int C::n' is private within this context)
class C { int n = 1; public: int get () const { return n; } };
int main () { C c; return c.n; }
