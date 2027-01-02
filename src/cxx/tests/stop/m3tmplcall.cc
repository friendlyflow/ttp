// stops, not yet: a function template's instance
template<typename T> T twice (T v) { return v + v; }
int main () { return twice (0); }
