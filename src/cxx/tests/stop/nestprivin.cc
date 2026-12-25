// stops: 'struct List::Impl' is private within this context
// a private nested class named by a class of another class's: g++ refuses it ('struct List::Impl' is private within this context)
class List { struct Impl { int pushes; }; public: struct Iter { int at; }; };
struct Other { struct In { int get () const { List::Impl i = { 1 }; return i.pushes; } }; };
int main () { Other::In o; return o.get (); }
