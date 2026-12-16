// M1 (Q9, the user's rule of 2026-12-15, b and ::): a namespace's classes, methods, constructors and operators;
// overloads in a namespace; definitions outside it by their qualified names; using-declarations of overloads; ADL of
// operators
#include <stdio.h>
namespace geo {
  enum Axis { X, Y };                 // geo::Axis, its enumerators geo::X, geo::Y
  struct Pt {
    int x, y;
    Pt (int a, int b);                // a constructor of a namespace's class, defined below
    int get (Axis a) const;
    ~Pt () { printf ("~Pt %d\n", x); }
  };
  Pt operator+ (const Pt &a, const Pt &b);   // found by its operands' namespace (ADL)
  int scale (int v) { return v * 2; }
  int scale (int v, int k) { return v * k; }  // overloads in a namespace: geo::scale int, geo::scale int, int
  extern int made;
  int norm (const Pt &p);
}
int geo::made = 0;                    // a namespace's variable defined outside it
geo::Pt::Pt (int a, int b) : x (a), y (b) { made++; }   // made: geo::made, the class's namespace
int geo::Pt::get (Axis a) const { return a == X ? x : y; }   // Axis and X: geo's
geo::Pt geo::operator+ (const Pt &a, const Pt &b) { return Pt (a.x + b.x, a.y + b.y); }
int geo::norm (const Pt &p) { return scale (p.x) + scale (p.y, 3); }   // scale: geo::scale, the definition's namespace
namespace geo { namespace detail { int twice (int v) { return scale (v); } } }   // scale from geo, around detail
int scale (double d) { return (int) (d * 100); }   // ::scale, no overload of geo::scale
int main ()
{
  geo::Pt p (1, 2), q (10, 20);
  geo::Pt r = p + q;                  // geo::operator+, by ADL
  int a = geo::norm (r);              // 22 + 66
  int b = norm (r);                   // geo::norm by ADL (r's class is geo's)
  using geo::scale;                   // a using-declaration: both geo::scale here, hiding ::scale
  int c = scale (4) + scale (2, 5);   // 8 + 10
  int d = ::scale (0.5) + geo::detail::twice (7);   // 50 + 14
  printf ("%d %d %d %d %d %d %d\n", a, b, c, d, r.get (geo::Y), geo::made, (int) geo::X);
  return 0;
}
