// stops, not yet: a template's argument of an array or function type
template<typename T> struct Box { T v; };
int main () { Box<int[2]> b; b.v[0] = 0; return b.v[0]; }
