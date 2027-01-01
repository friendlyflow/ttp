// a destructor of a class in a namespace calling its base's by name (~N::K / .), and delete through the vtable (gen/patches/cxxnsdtor.pl)
int g;
namespace N { struct K { virtual ~K () { g += 1; } int v; }; struct L : K { ~L () { g += 10; } }; }
int main () { { N::L l; l.v = 3; } N::K *p = new N::L; delete p; return g; }
