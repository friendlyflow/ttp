// M2 (Q18): the members C++ makes of a class with a base: its copy and move constructors call the base's (Shape (other),
// Shape ((Shape &&) other)), its assignments the base's operator= (Shape::operator= (other)), its destructor the base's last;
// a base without any (T) copied as a C struct's fields
#include <stdio.h>
static int log_n;
struct B { int k; B (int v) : k (v) {} B (const B &o) : k (o.k + 1) { log_n += 1; } B (B &&o) : k (o.k + 2) { o.k = 0; log_n += 10; }
  B &operator= (const B &o) { k = o.k + 3; log_n += 100; return *this; } B &operator= (B &&o) { k = o.k + 4; o.k = 0; log_n += 1000; return *this; }
  ~B () { log_n += 10000; } };
struct D : B { int m; D (int v) : B (v), m (v * 2) {} };
struct T { int t; };
struct E : T { int e; ~E () { log_n += 100000; } };
int main ()
{
  int r;
  {
    D a (5);
    D b (a);                 // copy: B (const B &)
    D c ((D &&) a);          // move: B (B &&)
    b = c;                   // copy assignment
    c = (D &&) b;            // move assignment
    E x; x.t = 3; x.e = 4;
    E y (x);
    r = a.k * 1000000 + b.k * 10000 + c.k * 100 + y.t * 10 + y.e;
  }
  printf ("%d %d\n", r, log_n);
  return 0;
}
