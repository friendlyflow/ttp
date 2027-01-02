// tmploutside: a class template's members defined outside it, its constructor, destructor, methods and static data
// member, each with its own parameters' names (template <typename U> U Box<U>::get), made for each instance; a namespace's
// template's member defined outside the namespace (ns::P<T>::first) (M3 step 3)
#include <stdio.h>
template <typename T> struct Box { T v; Box (T x); ~Box (); T get () const; T twice () const; static int count; };
template <typename U> Box<U>::Box (U x) : v (x) { count++; }
template <typename U> Box<U>::~Box () { printf ("bye %d\n", count--); }
template <typename U> U Box<U>::get () const { return v; }
template <typename U> U Box<U>::twice () const { return v + v; }
template <typename U> int Box<U>::count = 3;
namespace ns { template <class T> struct P { T a; T first (); }; }
template <class T> T ns::P<T>::first () { return a; }
int main ()
{
  Box<int> b (4);
  Box<const char *> s ("hi");
  ns::P<long> p;
  p.a = 9;
  printf ("%d %d %s %d %d %ld\n", b.get (), b.twice (), s.get (), Box<int>::count, Box<const char *>::count, p.first ());
  return 0;
}
