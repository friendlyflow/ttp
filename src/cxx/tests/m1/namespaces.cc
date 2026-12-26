// M1 (Q9, the user's rule of 2026-12-15, b and ::): a namespace is no node: its names are full names, io::put,
// io::fmt::put, and every use writes the full name; ::put is put. An unnamed namespace's names are its unit's (C's
// static); an inline namespace's names are the enclosing one's too, by their full name (v2::version); extern "C" keeps
// the C name. using-declarations, using-directives, aliases and ADL leave nothing: the found entity, by its full name
#include <stdio.h>
namespace io {                        // a namespace: its names are io::...
  int count = 0;                      // io::count, a global
  int put (int v) { count++; return v; }
  struct Buf { int n; int size () const { return n; } };
  int len (const Buf &b) { return b.n; }   // found by the argument's namespace (ADL), below
  namespace fmt {                     // nested: io::fmt::...
    int put (int v) { return v * 10; }
  }
}
namespace net {                       // another put, another namespace: no clash, no overloading
  int put (int v) { return v + 100; }
}
namespace io {                        // reopened (as a second header would): more of io
  int twice (int v) { return put (v) * 2; }   // put means io::put here, the nearest
}
namespace io::fmt { int width = 8; }  // C++17's nested definition, the same as namespace io { namespace fmt { ... } }
namespace {                           // unnamed: its names are this unit's alone (as C's static)
  int hidden = 5;
}
inline namespace v2 {                 // inline: its names are also the enclosing namespace's (std::__cxx11 does this)
  int version () { return 2; }
}
namespace f = io::fmt;                // an alias
int put (int v) { return -v; }        // ::put, the global namespace's
namespace net { extern "C" int c_put (int v) { return v + 1; } }   // net::c_put, but its symbol is C's c_put
int main ()
{
  int a = io::put (1) + net::put (2) + io::fmt::put (3);   // 1 + 102 + 30
  int b = ::put (4) + io::twice (5) + f::put (1);          // -4 + 10 + 10
  using io::Buf;                      // a using-declaration: Buf is io::Buf here
  Buf x = { 7 };
  int c = len (x) + x.size ();        // len is io::len, by x's namespace (ADL): 14
  {
    using namespace io::fmt;          // a using-directive: io::fmt's names seen here, as if global
    c += width;                       // io::fmt::width: 22 (put (0) here would be ambiguous, ::put or io::fmt::put)
  }
  printf ("%d %d %d %d %d %d %d %d\n", a, b, c, io::count, io::fmt::width, hidden, version (), v2::version () + net::c_put (0));
  return 0;
}
