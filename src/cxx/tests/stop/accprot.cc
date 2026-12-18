// stops: 'C::p' is protected within this context
// a protected field named outside its class (no class derives from it): g++ refuses it ('int C::p' is protected within this context)
class C { protected: int p = 1; };
int main () { C c; return c.p; }
