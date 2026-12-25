// stops: a call of an overloaded name that is ambiguous
// A using-directive's namespace and the global one each have a put (int): put (0) is ambiguous (g++ refuses it)
namespace io { int put (int v) { return v; } }
int put (int v) { return -v; }
int main () { using namespace io; return put (0); }
