// stops: unknown name
// this in a static method: g++ refuses it (this is unavailable for static member functions)
struct S { int k; static int f () { return this->k; } };
int main () { return S::f (); }
