// stops: a static data member its class does not declare
// a definition of a member the class has not: g++ refuses it (is not a static data member)
struct S { static int n; };
int S::m = 1;
int main () { return S::n; }
