// M2 (Q19): virtual functions: overrides with and without the word, a new virtual after the base's, calls through
// pointers, references and this; a qualified call is direct; the vptr at 0, the fields after it
#include <stdio.h>
struct Shape {
  int id;
  Shape (int i) : id (i) {}
  virtual int area () const { return 0; }            // a virtual function: Shape gets a vptr
  virtual const char *name () const { return "shape"; }
  int twice () const { return 2 * area (); }         // a virtual call inside a method: the object's area
};
struct Square : Shape {
  int side;
  Square (int i, int s) : Shape (i), side (s) {}
  int area () const override { return side * side; } // overrides Shape::area (the same slot)
  virtual int corners () const { return 4; }         // a new virtual: a slot after Shape's
};
struct Circle : Shape {
  int r;
  Circle (int i, int r) : Shape (i), r (r) {}
  int area () const { return 3 * r * r; }            // overrides without the word override
  const char *name () const { return "circle"; }
};
static int total (const Shape *const *v, int n) { int s = 0; for (int i = 0; i < n; i++) s += v[i]->area (); return s; }
int main ()
{
  Shape a (1);
  Square q (2, 3);
  Circle c (3, 2);
  const Shape *v[] = { &a, &q, &c };
  Shape &b = q;
  printf ("%d %d %d %s %s %d %d %d %d %d\n", total (v, 3), b.area (), q.twice (), b.name (), v[2]->name (),
          q.Shape::area (), q.corners (), c.twice (), (int) ((char *) &q.id - (char *) &q == sizeof (void *)),
          (int) ((char *) &q.side - (char *) &q.id));
  return 0;
}
