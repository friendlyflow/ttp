// Q17's example (the question's), its auto & and const auto * as the user chose them (Q17's follow-ups, (a))
#include <stdio.h>
#include <stddef.h>
constexpr int square (int x) { return x * x; }          // a constexpr function: callable at compile time and at run time
constexpr int N = square (3);                            // a constexpr variable: a constant, 9
static_assert (N == 9, "N is 9");                        // checked while compiling, nothing at run time
static_assert (sizeof (int) == 4);                       // C++17: no message
struct Pt { int x, y; constexpr int sum () const { return x + y; } };
constexpr Pt origin = { 1, 2 };                          // a constexpr object of a class
int table[square (2)];                                   // a constant expression: an array of 4
long total (const int *a, size_t n)
{
  auto s = 0L;                                           // auto: long, from 0L
  for (auto i = (size_t) 0; i < n; i++) s += a[i];       // auto: size_t
  return s;
}
auto twice (int v) { return v * 2; }                     // auto return type: int, from its return
auto half (int v) -> int { return v / 2; }               // a trailing return type
int main (int argc, char **argv)
{
  (void) argv;
  int k = argc + 2;                                      // 3 when run without arguments
  table[0] = square (k);                                 // square at run time: 9
  auto &first = table[0];                                // auto &: int &
  first += 1;
  const auto *p = &origin;                               // const Pt *
  constexpr int s = origin.sum ();                       // 3, at compile time
  switch (k) { case square (2) - 1: k = 30; break; default: k = 0; }   // a case of a constexpr call: 3
  if constexpr (sizeof (int) == 4) k += 1;               // if constexpr: only the branch taken is compiled
  printf ("%d %d %ld %d %d %d %d %zu\n", N, table[0], total (table, 4), twice (s), half (k), p->y, k,
          sizeof table / sizeof table[0]);
  return 0;   // g++: 9 10 10 6 15 2 31 4
}
