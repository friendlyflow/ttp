// stops: 'S::s' is private within this context
// a private static method called outside its class: g++ refuses it ('static int S::s()' is private within this context)
class S { static int s () { return 1; } public: static int t () { return s (); } };
int main () { return S::s (); }
