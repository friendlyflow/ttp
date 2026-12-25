// M1 (Q10): the operator functions a new or delete calls: the program's own global operator new and delete (a
// replacement: every new and delete of the program calls it, operator new[] and delete[] too, through it), a
// class's own operator new[] and delete[] (with the count's cookie: the class has a destructor), a class in a
// namespace, a class of one constructor, an array of a class without a destructor (no cookie), of a C type with
// fewer items (the rest 0), of a C struct, and delete of 0 (nothing called)
#include <stdio.h>
#include <stdlib.h>
static int news, deletes;
void *volatile sink;                  // (each address stored here, so that g++ -O2 keeps every new and delete: C++14 lets it
                                      // leave out a new and its delete whose address goes nowhere)
void *operator new (size_t n) { news++; return malloc (n); }
void operator delete (void *p) noexcept { deletes++; free (p); }
struct Pool {
  int v[2];
  void *operator new[] (size_t sz) { printf ("Pool new[] %d\n", (int) sz); return malloc (sz); }
  void operator delete[] (void *p) { printf ("Pool delete[]\n"); free (p); }
  ~Pool () { printf ("~Pool %d\n", v[0]); }
};
struct Pt { int x, y; };
struct One {
  long n;
  One (long k) : n (k * 2) { }
};
struct Tw {
  short a, b;
  Tw () : a (3), b (4) { }
};
namespace geo {
  struct P {
    int x;
    P (int a) : x (a) { printf ("geo::P %d\n", x); }
    P (int a, int b) : x (a + b) { printf ("geo::P %d\n", x); }
    ~P () { printf ("~geo::P %d\n", x); }
  };
}
static long sum (Tw *t, int k)
{
  long s = 0;
  for (int i = 0; i < k; i++) s += t[i].a * 10 + t[i].b;
  return s;
}
int main ()
{
  int *i = new int;
  sink = i;
  *i = 4;
  Pt *p = new Pt;
  sink = p;
  p->y = 3;
  Pool *q = new Pool[2];
  q[0].v[0] = 1;
  q[1].v[0] = 2;
  double *d = new double[3] { 1.5 };
  sink = d;
  One *o = new One (21);
  sink = o;
  Tw *t = new Tw[3];
  sink = t;
  geo::P *g = new geo::P (1, 2);
  sink = g;
  geo::P *ga = new geo::P[2] { 5, geo::P (6) };
  sink = ga;
  char *c = new char[5] { 'a', 'b' };
  sink = c;
  printf ("%d %d %g %g %ld %ld %d %d%d%d\n", *i, p->y, d[0], d[2], o->n, sum (t, 3), g->x + ga[1].x, c[1], c[2], c[4]);
  delete i;
  delete p;
  delete[] q;
  delete[] d;
  delete o;
  delete[] t;
  delete g;
  delete[] ga;
  delete[] c;
  geo::P *none = 0;
  delete none;
  delete[] none;
  printf ("%d %d\n", news > 0, deletes);    // (g++ -O2 still leaves out one new of the 8: news is 7 there)
  return 0;
}
