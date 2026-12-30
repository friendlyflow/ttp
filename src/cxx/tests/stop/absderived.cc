// stops: cannot declare variable 'h' to be of abstract type 'Half'
// a class that overrides one of its base's two pure functions is abstract too: g++ refuses its variable
struct Two { virtual int a () = 0; virtual int b () = 0; };
struct Half : Two { int a () override { return 1; } };
int main () { Half h; return h.a (); }
