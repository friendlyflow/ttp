// stops: a static_assert whose condition is no constant
// a static_assert of a variable's value: g++ stops (the value of 'n' is not usable in a constant expression)
int n = 3;
static_assert (n == 3, "n is 3");
int main () { return n; }
