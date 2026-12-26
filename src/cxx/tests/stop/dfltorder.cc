// stops: a parameter without a default argument after one with one
// a default before a parameter without one: g++ refuses it (default argument missing for parameter 2)
static int f (int a = 1, int b) { return a + b; }
int main () { return f (1, 2); }
