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
  box *a = new box (g);
  box *b = new box { g };
  box *c = new box (mk ());
  box *e = new box (cg);
  box *f = new box (rg);


  one *p = new one (o);
  one *q = new one { 5 };
  printf ("%d %d %d %d %d %d %d\n", a->at.y + a->kind, b->side[1], c->at.x + c->kind, e->kind, f->at.x, p->x, q->x);
  return a->kind;
}
