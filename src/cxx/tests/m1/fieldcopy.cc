// fieldcopy: a field of a class with a constructor and no copy members of its own, initialized in a constructor's list
// by an object of its class, f (a): C's copy of its bytes
#include <stdio.h>
struct V { int x, y; V (int a, int b) : x (a), y (b) { } };
struct P { V f, g; int n; P (V a, const V &b) : f (a), g (b), n (3) { } };
int main () { V v (1, 2), w (5, 6); P p (v, w); printf ("%d %d %d %d\n", p.f.x, p.f.y, p.g.y, p.n); return 0; }
