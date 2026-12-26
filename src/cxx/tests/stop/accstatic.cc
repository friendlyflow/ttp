// stops: 'S::v' is private within this context
// a private static data member named outside its class: g++ refuses it ('int S::v' is private within this context)
class S { static int v; public: static int get () { return v; } };
int S::v = 3;
int main () { return S::v; }
