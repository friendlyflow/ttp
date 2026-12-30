// delete through a later base's pointer (Q21's deleting thunk): the class's own operator delete, or the global one, gets
// the address of the whole object, not the base's part, as g++'s (a class's own sized operator delete: csema's "not yet")
#include <stdio.h>
#include <stdlib.h>
static void *volatile got;             // volatile: g++ 16 assumes a global operator delete changes nothing the program reads
static volatile int plain, global;
void operator delete (void *p) noexcept { got = p; global++; free (p); }
void operator delete (void *p, size_t) noexcept { got = p; global++; free (p); }   // g++ calls the sized one
struct A { long a; A () : a (1) {} virtual ~A () {} };
struct B { int b; B () : b (2) {} virtual ~B () {} virtual int f () { return b; } };
struct Own : A, B {                                  // its own operator delete
  int o;
  Own () : o (3) {}
  int f () override { return o; }
  static void *operator new (size_t n) { return malloc (n); }
  static void operator delete (void *p) { got = p; plain++; free (p); }
};
struct Glob : A, B { int g; Glob () : g (5) {} int f () override { return g; } };   // the global operator delete
int main ()
{
  Own *o = new Own;
  void *whole = o;
  B *b = o;
  int k1 = b->f ();
  delete b;
  int r1 = got == whole && (void *) b != whole;
  Own *o2 = new Own;
  whole = o2;
  A *a = o2;
  delete a;
  int r3 = got == whole;
  Glob *g = new Glob;
  whole = g;
  b = g;
  int k3 = b->f ();
  delete b;
  int r4 = got == whole;
  printf ("%d %d %d %d %d %d\n", k1, r1, r3, k3, r4, plain * 10 + global);
  return 0;
}
