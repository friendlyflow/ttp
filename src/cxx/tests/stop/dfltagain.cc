// stops: given again
// a parameter's default in two declarations: g++ refuses it (default argument given for parameter 1)
int f (int a = 1);
int f (int a = 1) { return a; }
int main () { return f (); }
