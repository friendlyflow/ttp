// auto (Q17's 1b): a local's type from its value, a function's result from its returns
#include <stdio.h>
#include <string.h>
static int sq (int x) { return x * x; }
auto add (long a, int b) { return a + b; }               // long
auto ratio (int a, int b) { return (double) a / b; }     // double
auto pick (bool big) { if (big) return 10u; return 3u; } // unsigned, both returns
auto first (const char *s) { return s[0]; }              // char
auto less (int a, int b) { return a < b; }               // bool
auto nothing (int *p) { *p += 1; }                       // void, no return
auto stop (int *p) { if (*p > 5) return; *p = 5; }       // void, return without a value
auto fact (int n) -> long { return n < 2 ? 1 : n * fact (n - 1); }   // trailing return type, recursive
auto down (int n) { if (n <= 0) return 0; return down (n - 1) + 1; } // recursive after its first return
int main ()
{
  auto a = 7;                        // int
  auto b = 2.5;                      // double
  auto c = 'x';                      // char
  auto d = 1ULL << 40;               // unsigned long long
  auto e = a < 10;                   // bool
  auto f = !a;                       // bool
  const auto g = a * 3;              // const int
  int arr[3] = { 4, 5, 6 };
  auto p = arr;                      // int *, the array's element's address
  auto q = &arr[1];                  // int *
  auto s = "abc";                    // const char *
  auto fn = sq;                      // int (*) (int)
  auto u = (unsigned short) 65535;   // unsigned short
  auto v = u + 1;                    // int (promoted)
  auto w = sizeof arr;               // size_t
  auto x = add (a, 1);
  int n = 0;
  nothing (&n);
  stop (&n);
  printf ("%d %.1f %c %llu %d %d %d %d %d %s %d %u %d %zu\n", a, b, c, d, e, f, g, p[2], *q, s, fn (5), u, v, w);
  printf ("%ld %.2f %u %c %d %d %ld %d %zu %zu %zu %zu\n", x, ratio (1, 4), pick (true), first ("hey"), less (1, 2), n, fact (5), down (4),
          sizeof c, sizeof d, sizeof e, sizeof x);
  return 0;
}
