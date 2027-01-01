// stops, not yet: new of a class without a constructor, of a value of a class derived from it
// (C++ copies the base part; ttpc would read the derived value as the first field's: csema stops, the master's "right or a clear stop")
#include <stdio.h>
struct pt { int x, y; };
struct box { pt at; int side[2]; int kind; };
struct one { int x; };
struct boxk : box { int extra; };
box mk () { box r = { { 1, 2 }, { 3, 4 }, 5 }; return r; }
int main ()
{
  box g = { { 6, 7 }, { 8, 9 }, 10 };
  const box cg = { { 11, 12 }, { 13, 14 }, 15 };
  const box &rg = g;
  boxk d;
  d.at.x = 21; d.at.y = 22; d.side[0] = 23; d.side[1] = 24; d.kind = 25; d.extra = 26;
  one o = { 4 };
  box *i = new box { d };
  return 0;

}
