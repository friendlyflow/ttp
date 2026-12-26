// C++'s scoped enums and underlying types (Q14, the user's 1b 2a 3a): two scoped enums of one constant's name, a
// namespace's and a function's own, constants named as instructions are, each underlying type's size, alignment and
// signedness in locals, fields, arrays, globals, parameters and results, a bitfield of an enum of a type
#include <stdio.h>
#include <stddef.h>
enum class Color { red, green = 5, blue };
enum class Light : short { red = -3, amber, green = 7 };
enum class Op : unsigned char { add, sub, mul = 250, div };
enum class Big : long long { lo = -5000000000LL, hi = 6000000000LL };
enum class Wide : unsigned long long { top = 0xF000000000000000ULL };
enum Tiny : signed char { tneg = -100, tpos = 100 };
enum Half : unsigned short { hmax = 65535 };
enum Exact : int { e0, e1 };
namespace geo { enum class Axis : unsigned char { x, y, z }; }
struct Rec { Op op; Light l; Tiny t; Big b; };
struct Bits { Exact e : 2; unsigned u : 3; };
static Op gops[3] = { Op::sub, Op::mul, Op::div };
static Light glight = Light::amber;
static Op next (Op o)
{
  switch (o) {
  case Op::add: return Op::sub;
  case Op::sub: return Op::mul;
  case Op::mul: return Op::div;
  default: return Op::add;
  }
}
static Light flip (Light l) { return l == Light::red ? Light::green : Light::red; }
static int name (geo::Axis a) { return a == geo::Axis::z ? 3 : a == geo::Axis::y ? 2 : 1; }
static long long wide (Big b) { return static_cast<long long> (b) / 1000; }
int main ()
{
  enum class Local : unsigned short { first = 40000, second };
  Local loc = Local::second;
  Color c = Color::green;
  Light l = Light::red;
  Op o = Op::mul;
  Rec r;
  Bits bits;
  Tiny t = tneg;
  Half h = hmax;
  int s;
  r.op = Op::div;
  r.l = Light::amber;
  r.t = tpos;
  r.b = Big::hi;
  bits.e = static_cast<Exact> (-1);
  bits.u = 5;
  printf ("%d %d %d %d\n", static_cast<int> (c), static_cast<int> (l), static_cast<int> (o), static_cast<int> (next (o)));
  printf ("%zu %zu %zu %zu %zu %zu %zu\n", sizeof (Color), sizeof (Light), sizeof (Op), sizeof (Big), sizeof (Tiny), sizeof (Half), sizeof (Rec));
  printf ("%zu %zu %zu %zu\n", alignof (Light), alignof (Op), alignof (Big), offsetof (Rec, b));
  printf ("%d %d %d %lld\n", static_cast<int> (r.op), static_cast<int> (r.l), (int) r.t, static_cast<long long> (r.b));
  printf ("%d %d %d\n", static_cast<int> (gops[0]), static_cast<int> (gops[2]), static_cast<int> (glight));
  printf ("%d %d %d %d\n", (int) t, (int) h, t < 0, h > 0);
  printf ("%d %lld %llx\n", static_cast<int> (flip (l)), wide (Big::lo), static_cast<unsigned long long> (Wide::top));
  printf ("%d %d %d\n", name (geo::Axis::x), name (geo::Axis::z), static_cast<int> (loc));
  printf ("%d %u\n", (int) bits.e, bits.u);
  s = 0;
  for (Op k = Op::add; k != Op::div; k = next (k)) s = s * 10 + static_cast<int> (k) % 10;
  printf ("%d %d %d\n", s, Light::amber < Light::green, Color::red == Color::blue);
  return 0;
}
