// M1 (Q6): operators, as the user chose them (1a, 2a): an operator on a class operand is an explicit call of its
// operator function, a method in the path shape (a / operator+ / b, d / operator[] / 1, d / operator() / 3), a free
// one as a call (operator* / 2 / c), with Q5's variant names where overloaded (operator++ prefix, operator++ int
// postfix, which passes 0); C's own operators on ints, doubles and pointers stay infix
#include <stdio.h>

struct V {
  int x, y;
  V (int a, int b) : x (a), y (b) { }
  V operator+ (const V &o) const { return V (x + o.x, y + o.y); }  // a method: a + b is a.operator+ (b)
  V &operator+= (const V &o) { x += o.x; y += o.y; return *this; }
  bool operator== (const V &o) const { return x == o.x && y == o.y; }
  int &operator[] (int i) { return i ? y : x; }                      // d[1] = 7: its result is an object
  int operator() (int k) const { return x * k + y; }                 // d (3): a call of an object
  V operator- () const { return V (-x, -y); }                        // unary minus
  V &operator++ () { ++x; return *this; }                            // ++d
  V operator++ (int) { V old (x, y); ++x; return old; }              // d++ (the int only tells them apart)
};
V operator* (int k, const V &v) { return V (k * v.x, k * v.y); }     // a free function: 2 * v
bool operator< (const V &a, const V &b) { return a.x < b.x; }

int use (V a, V b)
{
  V c = a + b;          // a.operator+ (b)
  c += a;               // c.operator+= (a)
  V d = 2 * c;          // operator* (2, c)
  d[1] = 7;             // d.operator[] (1) = 7
  int n = d (3);        // d.operator() (3)
  ++d;                  // d.operator++ ()
  d++;                  // d.operator++ (0)
  return (c == d) + (a < b) + n + (-a).x + a.operator+ (b).y + (1 + 2);   // an explicit call; 1 + 2 is int's own +
}

// more: overloads named by their types, const and non-const [], () of 0 and 2 arguments, --, !, ~, free -= and !=,
// an enum's operator, operator= from an int, operators inside methods, a class with a destructor's results
struct W;
bool operator!= (const W &a, const W &b);
struct W {
  int n;
  W (int k) : n (k) { printf ("W %d\n", n); }
  ~W () { printf ("~W %d\n", n); }
  W operator+ (const W &o) const { return W (n + o.n); }
  W operator+ (int k) const { return W (n + k); }
  int operator[] (int i) const { return n + i; }
  int &operator[] (int i) { return n; }
  int operator() () const { return n; }
  int operator() (int a, int b) const { return n * a + b; }
  W &operator-- () { --n; return *this; }
  W operator-- (int) { n--; return W (n + 1); }
  bool operator! () const { return n == 0; }
  int operator~ () const { return -n; }
  W &operator= (int k) { n = k; return *this; }
  int twice () const { return operator+ (*this).n; }
  bool same (const W &o) const { return !(*this != o); }
  int plus (const W &o) const { return operator+ (o).n + (*this)[1]; }
};
W &operator-= (W &a, const W &b) { a.n -= b.n; return a; }
bool operator!= (const W &a, const W &b) { return a.n != b.n; }

enum E { E1 = 1, E2 = 2, E4 = 4 };
E operator| (E a, E b) { return E ((int) a | (int) b); }

int more ()
{
  W p (10), q (3);
  const W &cq = q;
  int r = (p + q).n;
  r += (p + 5).n;
  {
    W s = p + q;          // the call's result is s: one destructor, at the block's end
    W t = W (s.n + 1);    // a class value is t
    printf ("s %d, t %d\n", s.n, t.n);
  }
  printf ("r %d, [] %d %d, () %d %d\n", r, cq[2], p[0], p (), p (2, 1));
  p[0] = 20;
  --p;
  p--;
  p -= q;
  printf ("p %d, ! %d %d, ~ %d, != %d\n", p.n, !p, !W (0), ~p, p != q);
  p = 4;
  int tw = p.twice ();
  int pl = p.plus (q);
  printf ("p %d, twice %d, plus %d, same %d\n", p.n, tw, pl, p.same (q));
  E e = E1 | E4;
  int i = E1 + E2;
  printf ("e %d, i %d\n", e, i);
  return p.n;
}

int main ()
{
  V a (1, 2), b (3, 4);
  printf ("use %d\n", use (a, b));
  printf ("more %d\n", more ());
  return 0;
}
