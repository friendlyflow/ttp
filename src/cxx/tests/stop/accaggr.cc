// stops: could not convert a brace-enclosed initializer list
// a list of values in braces for a class with a private field (no aggregate): g++ refuses it (could not convert '{1, 2}' from '<brace-enclosed initializer list>' to 'P')
struct P { int x; private: int z; public: int get () const { return x + z; } };
int main () { P p = { 1, 2 }; return p.get (); }
