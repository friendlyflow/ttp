#include <stdio.h>
#include <stdlib.h>
// virtual destructors: a virtual call while a base part is destroyed (the base's own), a pure destructor with a
// body, = default, override and final, a class's own operator delete reached through the base, delete of 0
static char log_s[64];
static int log_n, freed;
static void say (char c) { log_s[log_n++] = c; }
struct Base {
  virtual ~Base () = 0;                                // pure, with its body below: Base is abstract
  virtual char tag () const { return 'b'; }
  void show () const { say (tag ()); }
};
Base::~Base () { show (); say ('B'); }                // in Base's destructor tag () is Base's
struct Mid : Base {
  ~Mid () override { show (); say ('M'); }             // here tag () is Mid's
  char tag () const override { return 'm'; }
};
struct Leaf final : Mid {
  int *mem;
  Leaf () : mem ((int *) malloc (4)) {}
  ~Leaf () final { show (); free (mem); say ('L'); }
  char tag () const override { return 'l'; }
  static void operator delete (void *p) { freed++; free (p); }
};
struct Plain : Base {
  ~Plain () = default;                                 // virtual, as Base's: C++ writes it, not trivial
};
int main ()
{
  Base *a = new Leaf;
  Base *b = new Mid;
  Base *c = new Plain;
  Base *z = 0;
  delete a;
  say ('|');
  delete b;
  say ('|');
  delete c;
  delete z;
  { Mid m; }
  // sizes in pointers (one expect on every target): Base the vptr alone, Leaf the vptr and mem
  printf ("%s %d %zu %zu\n", log_s, freed, sizeof (Base) / sizeof (void *), sizeof (Leaf) / sizeof (void *));
  return 0;
}
