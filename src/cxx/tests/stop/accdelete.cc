// stops: 'W::~W' is private within this context
// delete of an object whose destructor is private: g++ refuses it ('W::~W()' is private within this context)
class W { ~W () {} public: W () {} static W *make () { return new W; } };
int main () { W *p = W::make (); delete p; return 0; }
