// tmplnames: an instance's type_info name, as g++'s _ZTS read raw (M3 step 3, the mangler): its template's name and
// its arguments (I ... E), types and values (L ... E, n for a minus), substitutions of names and types seen before
#include <stdio.h>
#include <typeinfo>
template <typename T> struct Box { T v; virtual ~Box () { } };
template <typename T, int N> struct Ring { T items[N < 0 ? -N : N]; };
template <typename T, typename A = Box<T>> struct Holder { A a; };
namespace ns { template <class T, unsigned N = 2> struct Pair { T a[N]; }; struct K { }; }
struct S { };
static const char *raw (const std::type_info &t) { return reinterpret_cast<const char *const *> (&t)[1]; }
int main ()
{
  printf ("%s\n", raw (typeid (Box<int>)));
  printf ("%s\n", raw (typeid (Box<const char *>)));
  printf ("%s\n", raw (typeid (Box<S *>)));
  printf ("%s\n", raw (typeid (Box<Box<S> >)));
  printf ("%s\n", raw (typeid (Ring<short, -3>)));
  printf ("%s\n", raw (typeid (Holder<int>)));
  printf ("%s\n", raw (typeid (Holder<S, Box<S *> >)));
  printf ("%s\n", raw (typeid (ns::Pair<long>)));
  printf ("%s\n", raw (typeid (ns::Pair<ns::K, 3>)));
  printf ("%s\n", raw (typeid (ns::Pair<ns::Pair<ns::K> >)));
  printf ("%s\n", raw (typeid (Box<const S *const *>)));
  printf ("%s\n", raw (typeid (Box<unsigned long>)));
  return 0;
}
