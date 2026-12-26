// stops: a static data member defined twice
// two definitions outside the class: g++ refuses it (redefinition)
struct S { static int n; };
int S::n = 1;
int S::n = 2;
int main () { return S::n; }
