#include <stdio.h>
static int gone;                                     // counts destructions: 1 a Shape's, 10 a Square's
struct Shape {                                       // abstract: it has a pure virtual function
  int id;
  Shape (int i) : id (i) {}
  virtual ~Shape () { gone += 1; }                   // a virtual destructor: delete through a Shape * runs the object's
  virtual int area () const = 0;                     // pure virtual: no Shape object exists, a derived class gives it
  virtual int sides () const { return 0; }
};
struct Square : Shape {
  int side;
  Square (int i, int s) : Shape (i), side (s) {}
  ~Square () { gone += 10; }                         // virtual too (its base's is)
  int area () const override { return side * side; }
  int sides () const override { return 4; }
};
struct Tri : Shape {
  int b, h;
  Tri (int i, int b, int h) : Shape (i), b (b), h (h) {}
  int area () const { return b * h / 2; }            // its destructor is C++'s, virtual
};
int main ()
{
  Shape *v[] = { new Square (1, 3), new Tri (2, 4, 5) };
  int s = 0;
  for (int i = 0; i < 2; i++) s += v[i]->area () + v[i]->sides ();
  for (int i = 0; i < 2; i++) delete v[i];            // the deleting destructor of the object's class
  {
    Square q (3, 2);                                 // a local: its destructor, then its base's
  }
  printf ("%d %d %zu\n", s, gone, sizeof (Square) - sizeof (void *));  // g++: 23 23 8 (the vptr, then id and side)
  return 0;
}
