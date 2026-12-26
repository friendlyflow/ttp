// stops: 'enum List::Kind' is private within this context
// a private nested enum's constant named outside its class: g++ refuses it ('List::Kind List::big' is private within this context)
class List { enum Kind { small, big }; Kind kind = small; public: int get () const { return kind; } };
int main () { return List::big; }
