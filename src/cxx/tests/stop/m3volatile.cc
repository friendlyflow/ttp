// stops, not yet: a volatile or ref-qualified method
struct S { int v; int get () volatile { return v; } };
int main () { S s; s.v = 0; return s.get (); }
