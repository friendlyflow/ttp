// M1 (Q4): references, T & and T &&: parameters, results, locals, fields, a global; every use is the
// object, binding takes its address; a const T & or a T && bound to a value holds a temporary
#include <stdio.h>

struct F {
  int m_fd;
  F (int fd) : m_fd (fd) { printf ("F %d\n", fd); }
  ~F () { printf ("~F %d\n", m_fd); }
  int get () const { return m_fd; }
};
static F make (int fd) { return F (fd); }

struct V {
  int *data;
  int &at (int i) { return data[i]; }
};
struct R {
  int &m_r;
  const F &m_f;
  R (int &r, const F &f) : m_r (r), m_f (f) { }
  int sum () const { return m_r + m_f.get (); }
  void bump () { m_r++; }
};

int gn = 40;
int &gr = gn;

static void inc (int &x) { x++; }
static int &pick (int *a, int i) { return a[i]; }
static int twice (const int &x) { return x * 2; }
static int show (const F &f) { printf ("show %d\n", f.get ()); return f.get (); }
static int take (F &&f) { printf ("take %d\n", f.get ()); return f.get (); }
static void swap (int &a, int &b) { int t = a; a = b; b = t; }
static int &bigger (int &a, int &b) { if (a > b) return a; return b; }

static int use (V &v, const F &f)
{
  int n = 1;
  int &r = n;
  inc (r);
  inc (n);
  pick (v.data, 0) = r;
  v.at (1) += 5;
  const int &c = 7;
  const double &d = n;
  F &&h = make (3);
  const F &k = F (4);
  printf ("bound\n");
  int *p = &r;
  *p += 1;
  int s = show (F (5)) + show (f) + take (make (6)) + twice (n + 1) + twice (c);
  printf ("n %d c %d d %d h %d k %d s %d same %d\n", n, c, (int) d, h.get (), k.get (), s, (int) (sizeof r == sizeof n));
  return n + c + h.get () + k.get ();
}

int main ()
{
  int a[3] = { 10, 20, 30 };
  V v;
  v.data = a;
  F f (2);
  int u = use (v, f);
  printf ("use %d a %d %d %d\n", u, a[0], a[1], a[2]);
  int x = 1, y = 2;
  swap (x, y);
  bigger (x, y) = 9;
  R q (x, f);
  q.bump ();
  inc (gr);
  printf ("x %d y %d sum %d gn %d gr %d\n", x, y, q.sum (), gn, gr);
  return u + x + gr;
}
