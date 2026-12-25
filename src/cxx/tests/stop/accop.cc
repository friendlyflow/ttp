// stops: 'V::operator+' is private within this context
// a private operator function an operator takes: g++ refuses it ('int V::operator+(int) const' is private within this context)
class V { int operator+ (int k) const { return k; } public: V () {} };
int main () { V v; return v + 1; }
