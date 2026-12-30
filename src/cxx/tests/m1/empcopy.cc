// copies of an empty base that shares its address with a field: an assignment or a copy of the base writes no byte
#include <stdio.h>
#include <string.h>
struct E { };
struct F { void f () { } };
struct D : E { char c; };
struct G : E, F { char c[3]; int n; };
struct H : E { int x; E e; char k; };
int main ()
{
  D d;
  d.c = 'x';
  E &e = d;
  E e0;
  e = e0;
  E e2;
  e = e2;
  D d2 (d);
  D d3;
  d3.c = 'y';
  d3 = d;
  G g;
  g.c[0] = 'a'; g.c[1] = 'b'; g.c[2] = 'c'; g.n = 7;
  E &ge = g;
  F &gf = g;
  ge = e0;
  F f0;
  gf = f0;
  G g2 = g;
  H h;
  h.x = 9; h.k = 'k';
  E &he = h;
  he = h.e;
  h.e = e0;
  printf ("%c %c %c %d %c%c%c %d %d %d %d %d %c %d %d\n", d.c, d2.c, d3.c, (int) sizeof (D), g.c[0], g.c[1], g.c[2], g.n,
          (int) sizeof (G), g2.n, (char *) &ge == (char *) &g, (char *) &gf == (char *) &g, h.k, h.x, (int) ((char *) &h.e - (char *) &h));
  return 0;
}
