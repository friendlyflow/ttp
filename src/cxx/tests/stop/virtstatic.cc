// stops: cannot be declared both 'virtual' and 'static'
// a static method that is virtual: g++ stops (member 'f' cannot be declared both 'virtual' and 'static')
struct A { virtual static int f () { return 1; } };
int main () { return A::f (); }
