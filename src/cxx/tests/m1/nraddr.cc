// Q8's 4a (the user's "like g++"): an object is built in its own place, no copy of its bytes after its constructor: the
// named return value and a returned class value or call's result in the caller's object, a local declared with one in
// that local. Me keeps a pointer to itself; each constructor notes its this, which must be the object the caller sees.
// Where elision is off (two locals, a return of either) the local has its own place and the move builds the result.
#include <stdio.h>
int moves = 0, bad = 0;
void *last;
struct Me {
  Me *self;
  int n;
  Me (int k) : self (this), n (k) { last = this; }
  Me (const Me &o) : self (this), n (o.n + 10) { last = this; }
  Me (Me &&o) : self (this), n (o.n + 100) { last = this; moves++; }
  ~Me () { if (self != this) bad++; }
};
Me m1 (int k) { return Me (k); }                              // a class value: built in the result
Me m2 (int k) { Me t (k); t.n++; return t; }                  // the named return value
Me m3 (int k) { return m2 (k); }                              // a call's result: built in the result
Me m4 (int k) { Me t = m1 (k); t.n += 2; return t; }          // the named return value, built by a call
Me m5 (int k) { Me t (k), u (k + 1); if (k > 3) return t; return u; }   // two: each moved into the result
Me m6 (int k) { for (int i = 0; i < 3; i++) { Me t (k + i); if (i == k) return t; } return Me (0); }
int take (Me p) { return (p.self == &p) + (last == &p) * 2; }
#define C(e) { moves = 0; Me x = e; printf ("%s n=%d self=%d this=%d moves=%d\n", #e, x.n, x.self == &x, last == &x, moves); }
int main ()
{
  C (m1 (1)) C (m2 (2)) C (m3 (3)) C (m4 (4)) C (m5 (5)) C (m5 (2)) C (m6 (1)) C (m6 (7)) C (Me (9))
  Me a (8);
  C (a)
  C ((Me &&) a)
  printf ("take %d %d\n", take (Me (3)), take (m2 (4)));
  printf ("bad %d\n", bad);
  return 0;
}
