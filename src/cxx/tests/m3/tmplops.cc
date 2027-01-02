// tmplops: an instance's operators, static const member, enum and typedef, a method calling another, an instance of
// an instance (Pair<Vec<int> >), an array sized by another instance's constant (M3 step 3)
#include <stdio.h>
template <typename T> struct Vec {
  T x, y;
  static const int dim = 2;
  enum kind { flat, deep };
  typedef T item;
  Vec (T a, T b) : x (a), y (b) { }
  Vec operator+ (const Vec &o) const { return Vec (x + o.x, y + o.y); }
  bool operator== (const Vec &o) const { return x == o.x && y == o.y; }
  item sum () const { return x + y; }
  item twice () const { return sum () * 2; }
  kind k () const { return dim > 1 ? deep : flat; }
};
template <typename T> struct Pair { T first, second; Pair (T a, T b) : first (a), second (b) { } T both () const { return first + second; } };
template <typename T> struct Stack { T items[Vec<int>::dim * 4]; int n; Stack () : n (0) { } void push (const T &v) { items[n++] = v; } T pop () { return items[--n]; } bool empty () const { return n == 0; } };
int main ()
{
  Vec<int> a (1, 2), b (3, 4);
  Vec<int> c = a + b;
  Stack<long> s;
  Pair<Vec<int> > w (a, c);
  s.push (c.sum ());
  s.push (w.both ().twice ());
  Vec<int>::item t = s.pop ();
  printf ("%d %d %d %d %d %d\n", c.sum (), t, (int) (c == Vec<int> (4, 6)), Vec<int>::dim, (int) c.k (), (int) s.empty ());
  return 0;
}
