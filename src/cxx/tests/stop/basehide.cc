// stops: too many arguments, no matching function
// the class's own area hides the base's area (int): g++ stops (no matching function for call to 'B::area(int)')
struct A { int x; int area (int k) { return x * k; } };
struct B : A { int area () { return 0; } };
int main () { B b; b.x = 2; return b.area (3); }
