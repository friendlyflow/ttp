// stops: a reference (not const) bound to a value
// auto & of a value: a non-const lvalue reference cannot bind to it: g++ stops
int main () { auto &r = 5; return r; }
