// stops: 'struct List::Impl' is private within this context
// a private nested class named outside its class: g++ refuses it ('struct List::Impl' is private within this context)
class List { struct Impl { int pushes; }; public: int get () const { return 1; } };
int main () { List::Impl i = { 1 }; return i.pushes; }
