#include <stdio.h>
struct Counter {
  int n = 0;
  void add () { n++; }
  void add (int k) { n += k; }
  int get () const { return n; }
};
class Stack : private Counter {                      // a private base: Stack uses Counter, is no Counter to others
public:
  using Counter::get;                                // a using-declaration: Counter's get public in Stack
  void push () { add (); }
};
struct Loud : Counter {
  using Counter::add;                                // brings both of Counter's add into Loud: its own add (int, int) hides them otherwise
  void add (int a, int b) { add (a + b); }
protected:
  using Counter::n;                                  // n protected in Loud
};
struct Louder : protected Loud {                     // a protected base: public and protected members protected here
  int twice () { add (2); return get () + n; }
};
int main ()
{
  Stack s;
  s.push ();
  s.push ();
  Loud l;
  l.add ();
  l.add (3, 4);
  Louder z;
  printf ("%d %d %d\n", s.get (), l.get (), z.twice ());   // g++: 2 8 4
  return 0;
}
