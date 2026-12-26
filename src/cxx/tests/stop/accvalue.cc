// stops: 'C::C' is private within this context
// a class value of a private constructor outside its class: g++ refuses it ('C::C(int)' is private within this context)
class C { int n; C (int v) : n (v) {} public: int get () const { return n; } };
int main () { return C (5).get (); }
