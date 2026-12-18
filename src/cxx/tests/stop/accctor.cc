// stops: 'C::C' is private within this context
// a private constructor used outside its class: g++ refuses it ('C::C(int)' is private within this context)
class C { int n; C (int v) : n (v) {} public: static C make () { return C (3); } int get () const { return n; } };
int main () { C c (4); return c.get (); }
