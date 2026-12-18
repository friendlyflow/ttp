// stops: a static method that is const
// a static method has no object to be const of: g++ refuses it (cannot have cv-qualifier)
struct S { static int f () const { return 1; } };
int main () { return S::f (); }
