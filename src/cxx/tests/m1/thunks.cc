// Q21's thunks: an override called through each base's pointer; a class whose second base has two bases of its own
// (a thunk for an override two levels down, and one of the middle class's); a class by value and a class result
// through a thunk (copies and destructions as g++'s); virtual calls in the bases' constructors and destructors (the
// vptr still the base's); delete through each base's pointer
#include <stdio.h>
static int copies, dtors;
struct Buf {                                         // counts its copies and its destructions
  int v;
  Buf (int x) : v (x) {}
  Buf (const Buf &o) : v (o.v) { copies++; }
  ~Buf () { dtors++; }
};
struct Big { long a, b, c, d; };                     // a result in memory
struct A {
  int a;
  A () : a (1) { printf ("A:%s ", who ()); }
  virtual ~A () { printf ("~A:%s ", who ()); }
  virtual const char *who () const { return "A"; }
};
struct B1 {
  int b1;
  B1 () : b1 (2) {}
  virtual ~B1 () { printf ("~B1:%d ", one ()); }
  virtual int one () const { return b1; }
};
struct B2 {
  long b2;
  B2 () : b2 (3) { printf ("B2:%d ", get ()); }
  virtual ~B2 () { printf ("~B2:%d ", get ()); }
  virtual int get () const { return (int) b2; }
  virtual int take (Buf x) { return x.v + (int) b2; }
  virtual Big make (int k) { Big r = { k, k, k, k }; return r; }
};
struct B : B1, B2 {                                  // a second base with two bases of its own
  int b;
  B () : b (4) { printf ("B:%d ", get ()); }
  ~B () { printf ("~B "); }
  int get () const override { return b * 10; }      // B2's: in B's vtable for its B2 a thunk of B's
};
struct C : A, B {                                    // its B2 is in B at B2's offset there
  int c;
  C () : c (5) { printf ("C "); }
  ~C () { printf ("~C "); }
  const char *who () const override { return "C"; }
  int one () const override { return c + 100; }     // B1's, at B's offset
  int take (Buf x) override { return x.v * 2 + c; } // B2's, two levels down
  Big make (int k) override { Big r = { k, c, k, c }; return r; }
};
static long words (const void *p, const void *q) { return ((const char *) p - (const char *) q) / (long) sizeof (void *); }
int main ()
{
  C *o = new C;
  printf ("\n");
  A *pa = o;
  B *pb = o;
  B1 *p1 = o;
  B2 *p2 = o;
  printf ("%s %d %d %d %d %ld %ld %ld\n", pa->who (), pb->one (), p1->one (), p2->get (), pb->get (), words (pb, o),
          words (p1, o), words (p2, o));
  Buf x (7);
  int t = p2->take (x);
  Big g = p2->make (9);
  printf ("%d %d %d %ld %ld %ld %ld\n", t, copies, dtors, g.a, g.b, g.c, g.d);
  delete p2;
  printf ("\n");
  B *bb = new B;
  B2 *q2 = bb;
  printf ("\n%d %d\n", q2->get (), q2->take (x));
  delete q2;
  printf ("\n");
  delete (B1 *) new C;
  printf ("\n");
  delete (A *) new C;
  printf ("\n%d %d\n", copies, dtors);
  return 0;
}
