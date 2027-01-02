// stops, not yet: a template's argument that is a class of a function or of an unnamed namespace
template<typename T> struct Box { T v; };
int main () { struct L { int x; }; Box<L> b; b.v.x = 0; return b.v.x; }
