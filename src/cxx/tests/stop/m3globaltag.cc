// stops, not yet: a tag of the global namespace by its ::
struct pair2 { int a, b; };
namespace n { struct ::pair2 p = { 0, 0 }; }
int main () { return n::p.a; }
