// stops: ambiguous
// a default makes the call ambiguous: f (1) could be either overload; g++ refuses it (call of overloaded is ambiguous)
static int f (int a) { return a; }
static int f (int a, int b = 0) { return a + b; }
int main () { return f (1); }
