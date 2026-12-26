// stops: a class named by a qualified name that its class or namespace does not declare
// a nested class defined outside a class that does not declare it: g++ refuses it ('Iter' in 'struct List' does not name a type)
struct List { int n; };
struct List::Iter { int at; };
int main () { return 0; }
