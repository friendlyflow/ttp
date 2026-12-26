// stops: has no default
// a call that leaves out an argument without a default: g++ refuses it (too few arguments)
static int f (int a, int b = 2) { return a + b; }
int main () { return f (); }
