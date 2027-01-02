// dynconsvb: dynamic_cast from a virtual base inside a constructor of its class: the offset to top of the
// construction vtable, the object found and its most derived object (batch 4 item 3)
#include <stdio.h>
#include <typeinfo>
static void *seen7c, *seen7d, *seen7e; static long ott;
struct VB { virtual ~VB () { } int v = 14; };
struct M7 : virtual VB { M7 () { VB *b = static_cast<VB *> (this); seen7e = b; ott = (*reinterpret_cast<long **> (b))[-2]; seen7c = dynamic_cast<M7 *> (b); seen7d = dynamic_cast<void *> (b); } int m = 15; };
struct F7 : M7 { int f = 16; };
int main () { F7 f7; char *o = (char *) &f7; printf ("M7 %d VB %d e %d ott %ld c %d d %d\n", (int) ((char *) static_cast<M7 *> (&f7) - o), (int) ((char *) static_cast<VB *> (&f7) - o), (int) ((char *) seen7e - o), ott, (int) ((char *) seen7c - o), (int) ((char *) seen7d - o)); return 0; }
