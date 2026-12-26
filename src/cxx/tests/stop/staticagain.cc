// stops: a static data member declared twice
// two static data members of one name: g++ refuses it (redeclaration)
struct S { static int n; static long n; };
int main () { return 0; }
