// batch 4 item 4 (Q23, the user's (a) of 2027-01-01 10:14): each class's type_info name as g++'s _ZTS, read raw (with
// the * g++ puts before a unit's own class's: name () leaves it out, == then takes the address): plain, a namespace's,
// nested, an unnamed namespace's (one of the same name in tinames/b.cc: equal names, unequal type_infos), a function's
// local class (two of one name: the discriminator), a method's, a static method's, main's, std's (St)
#include <stdio.h>
#include <typeinfo>
struct A { virtual ~A () { } };
namespace ns { struct K { virtual ~K () { } }; struct P { struct Q { virtual ~Q () { } }; }; }
namespace { struct U { virtual ~U () { } }; }
static U ua0;
const std::type_info &ua () { return typeid (ua0); }
const std::type_info &ub ();
static const std::type_info *r[12];
struct M { void m (int) const; static void s (char); };
void M::m (int) const { struct L { virtual ~L () { } }; r[0] = &typeid (L); }
void M::s (char) { struct L { virtual ~L () { } }; r[1] = &typeid (L); }
static void f (int x, A *, A *, const A &)
{
  if (x) { struct L { virtual ~L () { } }; r[2] = &typeid (L); }
  else { struct L { virtual ~L () { } int q; }; r[3] = &typeid (L); }
  { struct L { }; r[4] = &typeid (L); }
}
void g (ns::K *, ns::K) { struct W { }; r[5] = &typeid (W); }
static const char *raw (const std::type_info &t) { return reinterpret_cast<const char *const *> (&t)[1]; }
int main ()
{
  struct L { };
  A a;
  ns::K k;
  M mm;
  r[6] = &typeid (L);
  mm.m (1); M::s ('c'); f (1, &a, &a, a); f (0, &a, &a, a); g (&k, k);
  printf ("%s %s %s %s\n", raw (typeid (A)), raw (typeid (ns::K)), raw (typeid (ns::P::Q)), raw (typeid (std::type_info)));
  printf ("%s %s %d %d\n", raw (ua ()), raw (ub ()), ua () == ub (), ua () == ua ());
  for (int i = 0; i < 7; i++) printf ("%s%s", raw (*r[i]), i < 6 ? " " : "\n");
  printf ("%s %s\n", r[2]->name (), ua ().name ());
  return 0;
}
