// stops, not yet: a function template's instance
struct S { template<typename U> U same (U u) { return u; } };
int main () { S s; return s.same (0); }
