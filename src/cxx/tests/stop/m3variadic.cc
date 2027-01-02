// stops, not yet: a variadic template
template<typename... T> struct Tup { int n; };
int main () { Tup<int, char> t; t.n = 0; return t.n; }
