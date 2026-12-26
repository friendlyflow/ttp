// stops: 'W::~W' is private within this context
// a global of a class whose destructor is private: g++ refuses it ('W::~W()' is private within this context)
class W { ~W () {} public: W () {} };
W g;
int main () { return 0; }
