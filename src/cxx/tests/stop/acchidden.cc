// stops: unknown name
// a friend defined in its class, named by its namespace: only argument-dependent lookup finds it, g++ refuses it ('::peek' has not been declared)
class C { int n = 1; friend int peek (const C &c) { return c.n; } };
int main () { C c; return ::peek (c); }
