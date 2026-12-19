// stops: an auto variable declared without its value
// auto needs a value to take its type from: g++ stops (declaration of 'auto x' has no initializer)
int main () { auto x; x = 3; return x; }
