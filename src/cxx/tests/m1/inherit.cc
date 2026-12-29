#include <stdio.h>
static int log_n;                                    // counts constructions and destructions
struct Shape {                                       // the base class
  int id;
  char kind;
  Shape (int i) : id (i), kind ('s') { log_n += 1; }
  ~Shape () { log_n += 10; }
  int get () const { return id; }
  int area () const { return 0; }                    // Square's area hides it
};
struct Square : Shape {                              // single inheritance: a Square is a Shape, then its own fields
  char mark;                                         // g++ puts it in Shape's tail padding (Shape is no POD)
  int side;
  Square (int i, int s) : Shape (i), mark ('q'), side (s) { log_n += 100; }   // the base is built first
  ~Square () { log_n += 1000; }                      // then the base's destructor runs after this body
  int area () const { return side * side; }          // hides Shape::area
  int both () const { return area () + Shape::area () + id; }   // the base's members by name, a hidden one qualified
};
static int show (const Shape &s) { return s.get () + s.area (); }   // a Square passed as its Shape: the upcast
int main ()
{
  int r;
  {
    Square q (7, 3);
    Shape *p = &q;                                   // the upcast of an address: the same address here
    Shape &b = q;                                    // and of a reference
    r = q.id + q.get () + q.area () + q.Shape::area () + p->area () + b.get () + show (q) + q.both ();
    printf ("%d %d %c %c %zu %zu %d\n", r, (int) ((char *) p - (char *) &q), q.kind, q.mark, sizeof (Shape), sizeof (Square), log_n);
  }
  printf ("%d\n", log_n);
  return 0;
}
