// stops, not yet: a template's instance
template<typename T> struct Box { T v; };
int main () { Box<int> b; b.v = 0; return b.v; }
