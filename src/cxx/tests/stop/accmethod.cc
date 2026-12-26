// stops: 'C::step' is protected within this context
// a protected method called outside its class: g++ refuses it ('int C::step() const' is protected within this context)
class C { protected: int step () const { return 2; } public: int get () const { return step (); } };
int main () { C c; return c.step (); }
