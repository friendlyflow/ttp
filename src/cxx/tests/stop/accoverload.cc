// stops: 'E::f' is private within this context
// the overload a call picks is private (the public one is not taken instead): g++ refuses it ('int E::f(int)' is private within this context)
class E { int f (int k) { return k; } public: int f (double d) { return 2; } };
int main () { E e; return e.f (1); }
