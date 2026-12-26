// stops: a name that is ambiguous
// Two using-directives' namespaces both have a v: v is ambiguous where it is used (g++ refuses it)
namespace a { int v = 1; }
namespace b { int v = 2; }
using namespace a;
using namespace b;
int main () { return v; }
