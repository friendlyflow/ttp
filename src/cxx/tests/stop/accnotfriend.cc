// stops: 'C::n' is private within this context
// a friend's friend is none: friendship is not passed on; g++ refuses it ('int C::n' is private within this context)
class C { int n = 1; friend class F; };
class F { friend int g (const C &c); };
int g (const C &c) { return c.n; }
int main () { C c; return g (c); }
