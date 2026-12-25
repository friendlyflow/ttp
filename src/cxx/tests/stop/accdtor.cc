// stops: 'W::~W' is private within this context
// a local of a class whose destructor is private: g++ refuses it ('W::~W()' is private within this context)
class W { ~W () {} public: W () {} };
int main () { W w; return 0; }
