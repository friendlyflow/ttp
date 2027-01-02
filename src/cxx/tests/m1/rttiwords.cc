// batch 4 item 4 (Q23): ttpc's type_infos as g++'s, word for word, read back through typeid: each class's type_info
// kind (the runtime's class of it), name (), and for __si its base, for __vmi its flags, count and each base's
// offset and flags (virtual 1, public 2); and RTTI in a constructor (void *, and typeid during a base's constructor,
// the construction vtables' own RTTI word). The offsets differ by target: an expect of each
#include <stdio.h>
#include <typeinfo>
#include <string.h>
struct W { virtual ~W () { } int h = 1; };
struct NS : public virtual W { int n = 2; };                       // (1) a virtual base: __vmi, the vbase offset's place
struct NB : public virtual W { int b = 3; };
struct CW : public NS, NB { int l = 4; };                          // a diamond: flags 2
struct A { virtual ~A () { } int a = 5; };
struct X { virtual ~X () { } int x = 6; };
struct PB : private A, protected X { int p = 7; };                 // (2) private and protected bases: public bit 0
struct NP { int z = 8; };
struct PP : NP { virtual ~PP () { } int q = 9; };                  // (3) one public base not at 0: __vmi, not __si
struct S1 : A { int s = 13; };                                     // __si
namespace ns { struct K { virtual ~K () { } }; struct O { struct In { virtual ~In () { } }; }; }   // (5) names
namespace { struct Anon { virtual ~Anon () { } }; }
static void *seen6;
struct C6 : A { C6 () { seen6 = dynamic_cast<void *> (static_cast<A *> (this)); } };           // (6)
static const char *seen7a, *seen7b;
static void *seen7c;
struct VB { VB () { seen7a = typeid (*this).name (); } virtual ~VB () { } int v = 14; };
struct M7 : virtual VB { M7 () { seen7b = typeid (*this).name (); seen7c = dynamic_cast<M7 *> (static_cast<VB *> (this)); } int m = 15; };
struct F7 : M7 { int f = 16; };                                    // (7) M7 built as F7's base: construction vtables
static void show (const std::type_info &t)
{
  const char *k = typeid (t).name ();
  const void *const *w = reinterpret_cast<const void *const *> (&t);
  printf ("%s %s", t.name (), k);
  if (!strcmp (k, "N10__cxxabiv120__si_class_type_infoE")) printf (" base %s", static_cast<const std::type_info *> (w[2])->name ());
  if (!strcmp (k, "N10__cxxabiv121__vmi_class_type_infoE")) {
    const unsigned *u = reinterpret_cast<const unsigned *> (w + 2);
    const char *bi = reinterpret_cast<const char *> (w + 2) + 8;
    printf (" flags %u count %u", u[0], u[1]);
    for (unsigned i = 0; i < u[1]; i++) {
      const std::type_info *bt = *reinterpret_cast<const std::type_info *const *> (bi + i * 2 * sizeof (void *));
      long of = *reinterpret_cast<const long *> (bi + i * 2 * sizeof (void *) + sizeof (void *));
      printf (" [%s %ld %ld]", bt->name (), of >> 8, of & 255);
    }
  }
  printf ("\n");
}
int main ()
{
  show (typeid (W)); show (typeid (NS)); show (typeid (CW)); show (typeid (PB)); show (typeid (PP));
  show (typeid (S1)); show (typeid (ns::K)); show (typeid (ns::O::In)); show (typeid (Anon));
  C6 c6;
  F7 f7;
  printf ("%d %s %s %d\n", seen6 == static_cast<void *> (&c6), seen7a, seen7b, seen7c == static_cast<void *> (static_cast<M7 *> (&f7)));
  A *pa = new S1;
  printf ("%s %d\n", typeid (*pa).name (), dynamic_cast<S1 *> (pa) != 0);
  return 0;
}
