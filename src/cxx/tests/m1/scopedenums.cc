#include <stdio.h>
enum class Color { red, green = 5, blue };            // scoped: its names only as Color::red
enum class Small : unsigned char { a = 1, b = 200 };  // scoped, its underlying type given
enum Plain { one = 1, two };                          // C's: its names in the enclosing scope
enum Old : short { lo = -2, hi = 3 };                 // unscoped, its underlying type given
namespace geo { enum class Axis { x, y }; }
static int code (Color c)
{
  switch (c) {
  case Color::red: return 1;
  case Color::green: return 2;
  default: return 3;
  }
}
int main ()
{
  Color c = Color::blue;                              // 6
  Small s = Small::b;
  geo::Axis ax = geo::Axis::y;
  int n = static_cast<int> (c);                       // no implicit conversion to int
  Color d = static_cast<Color> (5);                    // nor from it
  bool lt = Color::red < c;                           // compared with each other
  printf ("%d %d %d %d %d %zu %zu %d %d\n", n, (int) s, code (d), lt, (int) ax, sizeof (Small), sizeof (Old), one + two, lo + hi);
  return 0;    // g++ (riscv64 and x86_64, -O2; riscv64 -O0): 6 200 2 1 1 1 2 3 1
}
