// M1 (Q5): overloads, as the user chose them: csema picks a call's overload by C++'s ranking (exact, promotion,
// conversion, ellipsis; & and && by the argument, const methods by the object), and the tree names the variant
// it chose by its parameters' type words; a lone function, an extern "C" one and a parameterless one keep their
// plain names; constructors are named the same way (t / S int / 5)
#include <stdio.h>

extern "C" int c_add (int a, int b) { return a + b; }

int add (int a, int b) { return a + b; }
double add (double a, double b) { return a + b; }
int add (int a) { return a + 1; }
int add () { return 7; }

static int lone (int k) { return k * 2; }

// an overload of glibc's extern "C" puts: the C one keeps its name
static int puts (int k) { printf ("puts %d\n", k); return k; }

struct V { int x; };

struct S {
  int n;
  S () : n (0) { }
  S (int k) : n (k) { }
  S (int k, int m) : n (k * m) { }
  ~S () { printf ("~S %d\n", n); }
  int get () { return n; }
  int get () const { return n + 100; }
  int twice () const { return get () * 2; }
  void put (int &x) { x = n; }
  void put (int &&x) { printf ("put && %d\n", x + n); }
  void put (V &v) { v.x = n + 2; }
};

struct W {
  S a, b;
  W () : a (3) { }
  ~W () { printf ("~W\n"); }
};

int tag (long) { return 1; }
int tag (char) { return 2; }

int kind (bool b) { return b ? 10 : 11; }
int kind (int i) { return 20 + i; }
int kind (const char *s) { return 30 + (s[0] - 'a'); }
int kind (char *s) { return 40 + (s[0] - 'a'); }
int kind (unsigned long u) { return 50 + (int) u; }
int kind (double d) { return 60 + (int) d; }

int ref (const int &x) { return x + 1000; }
int ref (int &x) { x++; return x; }

typedef unsigned long size_type;
int sz (size_type n) { return (int) n; }
int sz (const int a[2]) { return a[0] + a[1]; }

int many (int n, ...) { return n; }
int many (double d) { return (int) (d * 2); }

int main ()
{
  S s, t (5), u (2, 3);
  const S &c = s;
  S *p = &t;
  int v = 0, x = 4, two[2] = { 3, 4 };
  const int cx = 9;
  char buf[4] = "dog";
  V w = { 0 };
  s.put (v);
  s.put (v + 1);
  t.put (w);
  printf ("add %d %d %d %d, c_add %d, lone %d\n", add (1, 2), (int) add (1.5, 2.5), add (3), add (), c_add (1, 1), lone (4));
  printf ("get %d %d %d %d, twice %d, v %d, w.x %d\n", s.get (), c.get (), p->get (), u.get (), t.twice (), v, w.x);
  printf ("tag %d %d\n", tag (7L), tag ('x'));
  printf ("kind %d %d %d %d %d %d %d %d %d\n", kind (true), kind ('\003'), kind ((short) 3), kind ("abc"), kind (buf),
          kind (3UL), kind (1.5f), kind (x > 3), kind (2.0));
  int r1 = ref (x), r2 = ref (5), r3 = ref (cx);
  printf ("ref %d %d %d, x %d\n", r1, r2, r3, x);
  printf ("sz %d %d, many %d %d %d\n", sz (sizeof two), sz (two), many (1), many (2, 3, 4), many (2.5));
  puts (6);
  puts ("C's puts");
  {
    W o;
    printf ("W %d %d\n", o.a.get (), o.b.get ());
  }
  return 0;
}
