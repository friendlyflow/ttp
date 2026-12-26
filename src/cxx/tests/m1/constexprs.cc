// constexpr (Q17's 3b), static_assert (2a), if constexpr (4a)
#include <stdio.h>
constexpr int fib (int n) { return n < 2 ? n : fib (n - 1) + fib (n - 2); }
constexpr int sum_to (int n) { int s = 0; for (int i = 1; i <= n; i++) s += i; return s; }   // a loop and locals
constexpr unsigned char wrap (int v) { return v; }                                           // cut to its type
constexpr long shifted (long v, int k) { while (k-- > 0) v <<= 1; return v; }
constexpr int pick (int k)
{
  switch (k) { case 1: return 10; case 2: return 20; default: break; }
  if (k < 0) return -1; else return 0;
}
struct Box { int w, h; constexpr int area () const { return w * h; } constexpr int side (bool wide) const { return wide ? w : h; } };
constexpr Box unit = { 3, 4 };
constexpr int K = fib (10);                // 55
constexpr int S = sum_to (10);             // 55
static_assert (K == S, "fib 10 is the sum to 10");
static_assert (wrap (300) == 44);
static_assert (shifted (3, 4) == 48);
enum Size { small = pick (1), large = pick (2) + unit.area () };    // 10, 32
int cells[fib (6)];                        // 8
struct Grid { static constexpr int n = 4; int v[4]; };
static_assert (sizeof (Grid) == Grid::n * sizeof (int), "Grid holds 4 ints");
int classify (int x)
{
  switch (x) {
  case fib (5): return 1;                  // 5
  case sum_to (3) + 1: return 2;           // 7
  case unit.side (true): return 3;         // 3
  }
  return 0;
}
int main (int argc, char **argv)
{
  (void) argv;
  constexpr int local = sum_to (4) * 2;    // 20
  int runtime = fib (argc + 9);            // a call at run time: fib (10), 55
  int r = 0;
  if constexpr (sizeof (long) == 8) r = 64; else r = 32;
  if constexpr (local > 100) r += 1000;
  static_assert (local == 20);
  printf ("%d %d %d %d %d %d %zu %d %d %d %d %d %d %d %d\n", K, S, small, large, local, runtime, sizeof cells / sizeof cells[0],
          classify (5), classify (7), classify (3), classify (9), unit.area (), wrap (511), r == (int) (8 * sizeof (long)), Grid::n);
  return 0;
}
