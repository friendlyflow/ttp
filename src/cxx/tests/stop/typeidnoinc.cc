// stops: typeid without std::type_info
// (g++: must #include <typeinfo> before using typeid)
struct B { virtual ~B () {} };
int main () { B b; return typeid (b) == typeid (B) ? 0 : 1; }
