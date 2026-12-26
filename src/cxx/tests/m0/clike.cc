// M0: C++ semantics where C++ and C differ, in a unit with no class:
// bool, a char literal's type, a struct's or enum's name as a type,
// const ints as constants, f () without parameters, nullptr,
// declarations in conditions.
#include <stdio.h>

struct pair { int a, b; };
enum color { red, green = 5, blue };
const int N = 3;
static int table[N * 2] = { 1, 2, 3, 4, 5, 6 };

static int none () { return 42; }
static bool odd (int x) { return x & 1; }
static int find (int x) { for (int i = 0; i < N * 2; i++) if (table[i] == x) return i; return -1; }

int main ()
{
  pair p = { 3, 4 };
  color c = blue;
  bool b = 7;
  bool t = true, f = false;
  int *np = nullptr;
  printf ("sizeof 'a' %d, sizeof (bool) %d, b %d, t+t %d, !f %d\n", (int) sizeof 'a', (int) sizeof (bool), b, t + t, !f);
  printf ("pair %d %d, color %d, none %d\n", p.a, p.b, (int) c, none ());
  int odds = 0;
  for (int i = 0; i < N * 2; i++) odds += odd (table[i]);
  printf ("odds %d, np %d\n", odds, np == nullptr);
  if (int at = find (5)) printf ("5 at %d\n", at);
  if (int at = find (9) + 1) printf ("9 at %d\n", at - 1); else printf ("no 9\n");
  b = 0.5;
  printf ("b from 0.5: %d\n", b);
  return odds + (int) c;
}
