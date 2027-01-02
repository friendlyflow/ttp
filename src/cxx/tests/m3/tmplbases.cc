// tmplbases: an instance as a base (struct D : Base<int, D>, Der<T> : Box<T>), an instance's member types
// (Box<int>::value_type, typename Box<T>::value_type), its static method, an alias template (M3 step 3)
#include <stdio.h>
template <typename T> struct Box { typedef T value_type; using ptr = T *; T v; static T make (T x) { return x + 1; } };
template <typename T, typename Self> struct Base { T b; Self *self () { return static_cast<Self *> (this); } };
struct D : Base<int, D> { int d; };
template <typename T> struct Der : Box<T> { typename Box<T>::value_type w; T sum () { return this->v + w; } };
template <typename T> using BoxPtr = Box<T> *;
int main ()
{
  Box<int>::value_type a = 3;
  Box<long>::ptr p = 0;
  D x;
  x.b = 4; x.d = 5;
  Der<short> y;
  y.v = 6; y.w = 7;
  BoxPtr<int> q = 0;
  printf ("%d %d %d %d %d %d\n", a, Box<int>::make (8), x.self ()->d, (int) y.sum (), p == 0, q == 0);
  return 0;
}
