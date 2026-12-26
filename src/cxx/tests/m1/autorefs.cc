// auto under *, & and &&, a global's and a static's auto, auto of a class, auto x{v} (Q17's follow-ups, the user's (a))
#include <stdio.h>
struct Pt { int x, y; };
static int made, gone;
struct Res { int v; Res (int k) : v (k) { made++; } ~Res () { gone++; } int get () const { return v; } };
static Pt make_pt (int a, int b) { Pt p = { a, b }; return p; }
static Res make_res (int k) { return Res (k); }
int table[4] = { 1, 2, 3, 4 };
static int &slot (int i) { return table[i]; }
static const char *names[] = { "a", "bb", "ccc" };
auto limit = 10L;                       // long
static auto ratio = 2.5;                // double
auto pn = &names[1];                    // const char **
auto *gp = &table[2];                   // int *
const auto gs = "text";                 // const char *
auto big = 1ULL << 40;                  // unsigned long long
constexpr auto N = 3 * 4;               // const int, 12
auto gu = sizeof (Pt);                  // size_t
static int count_up () { static auto n = 0u; n++; return (int) n; }
int main ()
{
  auto &first = table[0];               // int &
  first += 10;
  const auto &cr = table[1];            // const int &
  auto &&rv = make_pt (5, 6);           // Pt &&: the call's temporary lives as long as rv
  auto &&lv = first;                    // int &: && of an lvalue
  lv++;
  auto *ip = &table[3];                 // int *
  const auto *cp = &table[2];           // const int *
  auto **pp = &ip;                      // int **
  auto *const fixed = &table[1];        // int *const
  auto &s = slot (2);                   // int &, a function's reference
  s *= 2;
  auto q = make_pt (7, 8);              // Pt, a call's class value
  auto w = q;                           // Pt, C's copy
  w.x++;
  auto x{5};                            // int
  auto c{'c'};                          // char
  auto d (2.5f);                        // float
  int k = 0;
  {
    auto &&rr = make_res (40);          // Res &&: destroyed at the block's end
    auto r2 = make_res (2);             // Res: destroyed at the block's end
    k = rr.get () + r2.get () + made * 100 + gone * 1000;
  }
  count_up ();
  printf ("%d %d %d %d %d %d %d %d %d %d %d\n", first, cr, rv.x, rv.y, lv, *ip, *cp, **pp, *fixed, s, table[2]);
  printf ("%d %d %d %d %c %.1f %d %d %d\n", q.x, q.y, w.x, x, c, (double) d, k, made, gone);
  printf ("%ld %.1f %s %d %s %llu %d %zu %d %zu %zu %zu\n", limit, ratio, *pn, *gp, gs, big, N, gu, count_up (), sizeof c, sizeof d, sizeof x);
  return 0;
}
