// Q15's example (the user's (b)): access marks first under members that are not public, a class written struct, a node friend
#include <stdio.h>
class Counter {                          // class: its members are private until a label says otherwise
  int n;                                 // private
  static int made;                       // private, static (Q13)
  Counter (int v) : n (v) { made++; }    // a private constructor: only members and friends build one
public:
  static Counter start () { return Counter (10); }   // a member may call it
  int get () const { return n; }
  void bump () { n += step (); }
  friend int peek (const Counter &c) { return c.n; }  // a friend defined in the class: found through its argument only
  friend class Audit;                    // each of Audit's members may use Counter's private ones
protected:                               // for derived classes (question 16); here the same as private
  int step () const { return 2; }
private:
  int spare = 0;
};
int Counter::made = 0;
class Audit {
public:
  static int total (const Counter &c) { return c.n + Counter::made + c.step () + c.spare; }
};
struct Pt {                              // struct: its members are public until a label says otherwise
  int x, y;
private:
  int z = 1;
public:
  int sum () const { return x + y + z; }
};
int main ()
{
  Counter c = Counter::start ();
  c.bump ();
  Pt p;                                  // Pt p = { 1, 2 }; is refused: a private member, so Pt is no aggregate
  p.x = 1;
  p.y = 2;
  printf ("%d %d %d %d %zu %zu\n", c.get (), peek (c), Audit::total (c), p.sum (), sizeof (Counter), sizeof (Pt));
  return 0;
}
