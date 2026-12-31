// Q21's example (the user's (a)): a node base for each base in order; the upcast to the second base adds its offset, a
// null pointer stays null; an override of the second base's function through its pointer (a thunk); delete through it
#include <stdio.h>
struct Shape {
  int id;
  Shape (int i) : id (i) {}
  virtual ~Shape () {}
  virtual int area () const { return 0; }
};
struct Named {                                       // a second base
  const char *name;
  Named (const char *n) : name (n) {}
  virtual ~Named () {}
  virtual const char *label () const { return name; }
};
struct Square : Shape, Named {                       // multiple inheritance: a Shape, then a Named, then its own
  int side;
  Square (int i, int s) : Shape (i), Named ("square"), side (s) {}
  int area () const override { return side * side; }
  const char *label () const override { return "sq"; }   // overrides Named's: called through a Named *, this is adjusted
};
static int ar (const Shape &s) { return s.area (); }
static const char *lb (const Named *n) { return n->label (); }
int main ()
{
  Square q (1, 3);
  Named *n = &q;                                     // the upcast to the second base: the address + 16 (8 on arm)
  Shape *s = &q;                                     // to the first: the same address
  Named *z = (Square *) 0;                           // a null pointer stays null
  printf ("%d %s %s %d %d %d %d\n", ar (q), lb (&q), n->label (), (int) (((char *) n - (char *) &q) / sizeof (void *)),
          (int) ((char *) s - (char *) &q), z == 0, (int) (sizeof (Square) / sizeof (void *)));   // in words: the same on arm
  Named *h = new Square (2, 4);
  delete h;                                          // through the second base: its deleting destructor's thunk
  return 0;
}
