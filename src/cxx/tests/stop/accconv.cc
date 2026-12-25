// stops: 'V::operator int' is private within this context
// a private conversion operator a conversion takes: g++ refuses it ('V::operator int() const' is private within this context)
class V { operator int () const { return 3; } public: V () {} };
int main () { V v; int k = v; return k; }
