// M2 (Q18, the user's "b, L1" of 2026-12-20): single inheritance: a class names its base (struct / base / Shape), the
// base's members are its own (found through it by ttpc), a hidden one by its class (Shape::area), the base built first
// and destroyed last, an upcast written without a cast; the layout as g++'s: a base that is not POD for layout lends
// its tail padding (Square's mark), a POD base keeps it (base / whole / Pod), an empty base takes no bytes
#include <stdio.h>
static int order;                                 // the constructions and destructions, a digit each
static void note (int d) { order = order * 10 + d; }
struct Shape {
  int id;
  char kind;
  Shape (int i) : id (i), kind ('s') { note (1); }
  ~Shape () { note (2); }
  int get () const { return id; }
  int area () const { return 0; }
  int twice () const { return 2 * get (); }        // a base's method calling its own: on a derived object too
protected:
  int secret () const { return 7; }
};
struct Square : Shape {
  char mark;                                      // in Shape's tail padding (Shape is not POD: its constructor)
  int side;
  Square (int i, int s) : Shape (i), mark ('q'), side (s) { note (3); }
  ~Square () { note (4); }
  int area () const { return side * side; }       // hides Shape::area
  int both () const { return area () + Shape::area () + id + secret (); }
};
struct Tagged : Square {                          // a chain: Tagged, Square, Shape
  short tag;
  Tagged (int t) : Square (t, t + 1), tag ((short) (t * 10)) { note (5); }
  int all () const { return tag + side + id + get () + Square::area (); }
};
struct Pod { int a; char b; };                    // POD for layout: its padding kept
struct Ext : Pod { char c; };
struct Empty {};
struct Wrap : Empty { int v; };                   // an empty base: no bytes
struct Def { int d; Def () : d (9) { note (6); } ~Def () { note (7); } };
struct Plain : Def { int e = 1; };                // C++'s own constructor and destructor call Def's
static int show (const Shape &s) { return s.get () + s.area (); }
static int peek (const Shape *p) { return p->id; }
int main ()
{
  int r;
  {
    Square q (7, 3);
    Shape *p = &q;
    Shape &b = q;
    r = q.id + q.get () + q.area () + q.Shape::area () + p->area () + b.get () + show (q) + q.both () + q.twice ();
    printf ("%d %d %c %c %d\n", r, (int) ((char *) p - (char *) &q), q.kind, q.mark, peek (&q));
  }
  printf ("order %d\n", order);
  order = 0;
  {
    Tagged t (2);
    const Shape *s = &t;
    Square *sq = &t;
    printf ("%d %d %d %d %d\n", t.all (), s->get (), sq->area (), t.tag, show (t));
  }
  printf ("order %d\n", order);
  order = 0;
  {
    Ext e;
    e.a = 1; e.b = 2; e.c = 3;
    Ext f = e;
    Wrap w;
    w.v = 5;
    Plain pl;
    printf ("%d %d %d %d\n", f.a + f.b + f.c, w.v, pl.d + pl.e, (int) ((char *) &e.c - (char *) &e));
  }
  printf ("order %d\n", order);
  printf ("%zu %zu %zu %zu %zu %zu %zu\n", sizeof (Shape), sizeof (Square), sizeof (Tagged), sizeof (Pod), sizeof (Ext),
          sizeof (Wrap), sizeof (Plain));
  return 0;
}
