// tmplclass: class templates' instances (M3 step 3, the user's answers of 2026-12-30): Box<int>, Box<const char * pointer>,
// an explicit specialisation Box<bool>, a value argument Ring<short, 3>, a default left out of the name Holder<int>, a
// namespace's ns::Pair<long>; only the members used are made (Box<const char *> has no twice, whose v + v would not compile)
#include <stdio.h>
template <typename T> struct Box {
  T v;
  Box (T x) : v (x) {}
  T get () const { return v; }
  T twice () const { return v + v; }
};
template <> struct Box<bool> { bool v; Box (bool x) : v (!x) {} bool get () const { return v; } };
template <typename T, int N> struct Ring { T items[N]; int size () const { return N; } };
template <typename T, typename A = Box<T>> struct Holder { A a; Holder (T x) : a (x) {} };
namespace ns {
  template <class T, unsigned N = 2> struct Pair { T a[N]; T first () const { return a[0]; } };
}
int main ()
{
  Box<int> b (4);
  Box<const char *> s ("hi");
  Box<bool> f (true);
  Ring<short, 3> r;
  Holder<int> h (7);
  ns::Pair<long> p;
  p.a[0] = 11; p.a[1] = 12;
  printf ("%d %d %s %d %d %ld %d\n", b.get (), b.twice (), s.get (), f.get (), r.size (), p.first (), (int) sizeof (ns::Pair<char, 5>));
  return h.a.get () - 7;
}
