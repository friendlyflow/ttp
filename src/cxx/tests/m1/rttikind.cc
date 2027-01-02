// rttikind: the kind of a class's type_info, g++'s: __si_ for one public non-virtual base at offset 0, empty or not,
// else __vmi_ (S5's empty base is not at 0) (batch 4 item 4)
#include <stdio.h>
#include <typeinfo>
struct E { };
struct EM { static int k; void f () { } };
struct E2 : E { };
struct F { int x; };
struct S1 : E { virtual ~S1 () { } };
struct S2 : EM { virtual ~S2 () { } };
struct S3 : E2 { virtual ~S3 () { } };
struct S4 : F { virtual ~S4 () { } };
struct S5 : F, E { virtual ~S5 () { } };
struct S6 : E { int y; };
// (typeid of a reference: through the vtable, the type_info's own class)
static const char *kind (const std::type_info &t) { return typeid (t).name (); }
int main ()
{
  S1 a; S2 b; S3 c; S4 d; S5 e; S6 f;
  printf ("%s %s\n", typeid (a).name (), kind (typeid (a)));
  printf ("%s %s\n", typeid (b).name (), kind (typeid (b)));
  printf ("%s %s\n", typeid (c).name (), kind (typeid (c)));
  printf ("%s %s\n", typeid (d).name (), kind (typeid (d)));
  printf ("%s %s %d\n", typeid (e).name (), kind (typeid (e)), (int) ((char *) (E *) &e - (char *) &e));
  printf ("%s %s\n", typeid (f).name (), kind (typeid (f)));
  return 0;
}
