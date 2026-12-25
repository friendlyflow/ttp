// stops: an rvalue reference bound to an object
// const auto && of an lvalue: an rvalue reference cannot bind to it: g++ stops
int main () { int n = 3; const auto &&r = n; return r; }
