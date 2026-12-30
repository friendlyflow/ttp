// stops: = 0 on a method that is not virtual
// = 0 on a method that is not virtual: g++ refuses it (initializer specified for non-virtual method)
struct A { int f () = 0; };
int main () { return 0; }
