// stops, not yet: an instance of a template that has partial specialisations
template<typename T> struct Box { T v; };
template<typename T> struct Box<T *> { T *p; };
int main () { Box<int> b; b.v = 0; return b.v; }
