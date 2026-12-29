// a class's static data members named in its own declarations: the array counts of int v[n] and char w[m] (n, m its
// static const and constexpr members), as g++ (a csema fault the master noted, 2026-12-21)
#include <stdio.h>
struct G { static const int n = 4; int v[n]; static constexpr int m = n * 2; char w[m]; int sum () const { int s = 0; for (int i = 0; i < n; i++) s += v[i]; return s; } };
int main () { G g; for (int i = 0; i < G::n; i++) g.v[i] = i + 1; printf ("%d %zu %d\n", g.sum (), sizeof (G), G::m); return 0; }
