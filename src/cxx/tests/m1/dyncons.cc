// dyncons: typeid (*this) and dynamic_cast in constructors of a class with a virtual base, while it is being built:
// each constructor's class, as g++'s construction vtables have them (batch 4 item 3)
#include <stdio.h>
#include <typeinfo>
static const char *seen7a, *seen7b;
static void *seen7c, *seen7d;
struct VB { VB () { seen7a = typeid (*this).name (); } virtual ~VB () { } int v = 14; };
struct M7 : virtual VB { M7 () { seen7b = typeid (*this).name (); seen7c = dynamic_cast<M7 *> (static_cast<VB *> (this)); seen7d = dynamic_cast<void *> (static_cast<VB *> (this)); } int m = 15; };
struct F7 : M7 { int f = 16; };
int main () { F7 f7; printf ("%s %s %d %d %s\n", seen7a, seen7b, seen7c == static_cast<void *> (static_cast<M7 *> (&f7)), seen7d == static_cast<void *> (static_cast<M7 *> (&f7)), typeid (*static_cast<VB *> (&f7)).name ()); return 0; }
