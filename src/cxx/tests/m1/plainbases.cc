// Q21 (a) without virtual functions, as gdb's inferior and thread_info (refcounted_object, intrusive_list_node): each
// base's fields and methods at its offset, an upcast to each (a null stays null), a cast down, a POD base kept whole
#include <stdio.h>
struct Counted {
  int refs;
  Counted () : refs (0) {}
  void incref () { refs++; }
  int count () const { return refs; }
};
struct Node {
  Node *next, *prev;
  Node () : next (0), prev (0) {}
  bool linked () const { return next != 0; }
};
struct Small { int t; char tag; };                   // POD for layout: what follows goes after its padding (whole)
struct Mark {                                        // not POD: what follows goes into its padding
  int m;
  char c;
  Mark () : m (1), c ('m') {}
};
struct Inferior : Counted, Node, Small, Mark {
  char own;
  int num;
  Inferior (int n) : own ('o'), num (n) { tag = 'i'; t = 2; }
  int twice () { incref (); incref (); return count () + num + m; }   // the bases' methods and fields on this
};
static int refs_of (const Counted *c) { return c ? c->count () : -1; }
static long gap (const void *a, const void *b) { return (const char *) a - (const char *) b; }
int main ()
{
  Inferior a (5), b (7);
  a.next = &b;                                       // to Node *: the address + Node's offset
  Node *n = &b;
  Inferior *back = static_cast<Inferior *> (n);     // down: the address - Node's offset
  Small *sm = &a;
  Mark *mk = &a;
  Node *z = (Inferior *) 0;
  Counted &r = b;
  r.incref ();
  int tw = a.twice ();
  printf ("%d %d %d %d %d %c %c %c %d %d %d\n", tw, refs_of (&a), refs_of (&b), refs_of ((Inferior *) 0),
          a.linked (), sm->tag, mk->c, a.own, back == &b, z == 0, static_cast<Inferior *> (a.next)->num);
  printf ("%ld %ld %ld %ld %d\n", gap (n, &b) / (long) sizeof (void *), gap (sm, (Node *) &a) / (long) sizeof (void *),
          gap (mk, sm), gap (&a.own, mk), sizeof (Inferior) == 4 * sizeof (void *) + 16);   // the same on arm
  return 0;
}
