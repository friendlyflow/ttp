// stops: 'W::~W' is private within this context
// a temporary of a class whose destructor is private: g++ refuses it ('W::~W()' is private within this context)
class W { ~W () {} public: W () {} int get () const { return 1; } };
int main () { return W ().get (); }
