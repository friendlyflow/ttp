// stops, not yet: __builtin_is_constant_evaluated in a global's initializer (g++ evaluates it as a constant, 1)
// (in a function's code it is 0, the path a program that runs takes: m1/consteval; g++ folds a global's to 1)
int g = __builtin_is_constant_evaluated ();
int main () { return g; }
