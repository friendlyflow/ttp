// tmplmix: a template parameter as a base (Mix<Base1>), a namespace's instance returned by value and named after using
// namespace, a static method and a member alias of an instance (M3 step 3)
#include <stdio.h>
struct Base1 { int b = 5; int getb () const { return b; } };
template <class B> struct Mix : B { int m = 2; int both () const { return this->getb () + m; } };
namespace lib { template <class T> struct Opt { bool has; T v; Opt () : has (false), v () { } Opt (T x) : has (true), v (x) { } T or_else (T d) const { return has ? v : d; } }; }
using namespace lib;
Opt<int> find (int k) { if (k > 0) return Opt<int> (k * 10); return Opt<int> (); }
template <class T> struct Counter { static int n; static int next () { return ++n; } using value = T; };
template <class T> int Counter<T>::n = 0;
int main ()
{
  Mix<Base1> x;
  Opt<int> a = find (3), b = find (-1);
  Counter<char>::next ();
  Counter<char>::value c = 'A';
  printf ("%d %d %d %d %c\n", x.both (), a.or_else (1), b.or_else (1), Counter<char>::next (), c);
  return 0;
}
