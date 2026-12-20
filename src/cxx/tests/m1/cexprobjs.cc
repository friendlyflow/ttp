// a constexpr object built by its constructor: csema runs the constructor while compiling, the tree has its fields
// (Q17's follow-ups, the user's (a)): origin: / constexpr / Pt / fields / 2 / 2
#include <stdio.h>
static int calls;
struct Pt {
  int x, y;
  constexpr Pt (int a, int b) : x (a * 2), y (b) {}
  constexpr int sum () const { return x + y; }
};
struct Box {
  Pt lo, hi;
  int tag = 7;                                         // a default member initializer
  constexpr Box (int a, int b) : lo (a, a), hi (b, b + 1) {}
  constexpr int area () const { return (hi.x - lo.x) * (hi.y - lo.y); }
};
struct Cnt {
  int n;
  explicit constexpr Cnt (int k) : n (0) { for (int i = 0; i < k; i++) n += i; }   // a body that loops
};
struct Rt { int v; Rt (int k) : v (k) { calls++; } };  // no constexpr: built at run time
constexpr Pt make (int k) { return Pt (k, k + 1); }
constexpr Pt origin (1, 2);                            // x 2, y 2
constexpr Box box (1, 3);                              // lo 2 1, hi 6 4, tag 7
constexpr Cnt tri (5);                                 // 0+1+2+3+4 = 10
constexpr Pt made = make (4);                          // a constexpr function's class value: 8 5
static_assert (origin.x == 2 && box.area () == 12 && tri.n == 10 && made.sum () == 13, "worked out");
int grid[origin.sum ()];                               // 4
Rt rt (3);
int main ()
{
  constexpr Pt local (10, 20);                         // in a function too: 20 20
  static constexpr Pt kept (3, 4);                     // a static's: 6 4
  int k = 1;
  switch (k + 39) { case local.sum (): k = 100; break; default: k = 0; }
  Pt run (k, 1);                                       // a constexpr constructor called at run time: 200 1
  printf ("%d %d %d %d %d %d %d %d %d\n", origin.x, origin.y, box.lo.y, box.hi.x, box.hi.y, box.tag, box.area (), tri.n, made.y);
  printf ("%d %d %d %d %zu %d %d %d %d\n", local.x, local.sum (), kept.x, kept.y, sizeof grid / sizeof grid[0], k, run.x, run.y, rt.v + calls);
  return 0;
}
