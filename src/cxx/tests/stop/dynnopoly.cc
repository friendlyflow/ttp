// stops: dynamic_cast of an object of a class that is not dynamic
// (g++: source type is not polymorphic): a cast down that runs needs the object's vtable
struct B { int b; };
struct D : B { int d; };
int f (B *p) { D *d = dynamic_cast<D *> (p); return d ? d->d : -1; }
int main () { D x; return f (&x); }
