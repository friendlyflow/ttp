// stops: direct-list-initialization of auto requires exactly one element
// auto x{1, 2}: C++17 deduces from one value in braces only: g++ stops
int main () { auto x{1, 2}; return x; }
