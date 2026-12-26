// C++'s access and friends (Q15, the user's (b)): marks first under members that are not public, a node friend
#include <stdio.h>
#include <stddef.h>
namespace geo {
class Pt {
  int x, y;
  // a friend operator defined in the class: found only through its arguments
  friend bool operator== (const Pt &a, const Pt &b) { return a.x == b.x && a.y == b.y; }
  // a friend declared here, defined in the namespace below
  friend int dot (const Pt &a, const Pt &b);
  // a friend class the namespace declares here first
  friend class Grid;
public:
  Pt (int a, int b) : x (a), y (b) {}
  int sum () const { return x + y; }
};
int dot (const Pt &a, const Pt &b) { return a.x * b.x + a.y * b.y; }
class Grid {
  int w;
public:
  Grid (int k) : w (k) {}
  int at (const Pt &p) const { return p.y * w + p.x; }
};
}
// a private constructor and destructor: only its members make and destroy one; no copy
class Once {
  int v;
  Once (int k) : v (k) {}
  ~Once () { made--; }
  Once (const Once &) = delete;
public:
  static int made;
  static Once *make (int k) { made++; return new Once (k); }
  static void drop (Once *p) { delete p; }
  int get () const { return v; }
};
int Once::made = 0;
// a private overload, a private static member, protected, a friend function
class Acct {
  long bal = 0;
  static int opened;
  void add (long k) { bal += k; }
public:
  Acct () { opened++; }
  void add (int k) { add ((long) k * 2); }
  long balance () const { return bal; }
  static int count () { return opened; }
protected:
  long fee () const { return 1; }
  friend long net (const Acct &a);
};
int Acct::opened = 0;
long net (const Acct &a) { return a.bal - a.fee (); }
// a struct with a private field: no aggregate, but value-initialized by = {}
class Box {
  int x;
public:
  int get () const { return x; }
  void set (int v) { x = v; }
};
// a friend method of another class
class Keeper;
class Viewer {
public:
  int show (const Keeper &k) const;
};
class Keeper {
  int secret = 41;
  friend int Viewer::show (const Keeper &) const;
};
int Viewer::show (const Keeper &k) const { return k.secret + 1; }
// overloaded friends
class Two {
  int n = 3;
  friend int peek (const Two &t);
  friend int peek (const Two &t, int k);
};
int peek (const Two &t) { return t.n; }
int peek (const Two &t, int k) { return t.n * k; }
// a class of private fields only, its size and a friend that reads them
struct Raw {
private:
  char c;
  int l;
  short s;
  friend long rawsum (const Raw &r);
public:
  Raw () : c (1), l (20), s (300) {}
};
long rawsum (const Raw &r) { return r.c + r.l + r.s; }
int main ()
{
  geo::Pt p (2, 3), q (2, 3), r (4, 1);
  geo::Grid g (10);
  int e1 = p == q;
  int e2 = p == r;
  printf ("%d %d %d %d %d\n", e1, e2, dot (p, r), geo::dot (q, r), g.at (r));
  Once *o = Once::make (7);
  int ov = o->get ();
  int om = Once::made;
  Once::drop (o);
  printf ("%d %d %d\n", ov, om, Once::made);
  Acct a, b;
  a.add (5);
  b.add (1);
  printf ("%ld %ld %ld %d\n", a.balance (), net (a), net (b), Acct::count ());
  Box x = {};
  int bx = x.get ();
  x.set (9);
  printf ("%d %d\n", bx, x.get ());
  Keeper k;
  Viewer v;
  Two t;
  printf ("%d %d %d\n", v.show (k), peek (t), peek (t, 5));
  Raw w;
  printf ("%ld %zu %zu\n", rawsum (w), sizeof (Raw), sizeof (geo::Pt));
  return 0;
}
