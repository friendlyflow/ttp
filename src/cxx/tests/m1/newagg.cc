#include <stdio.h>
struct pt { int x, y; };
struct box { pt at; int side[2]; int kind; };
struct none { };
int main ()
{
  box *a = new box { { 1, 2 }, { 3, 4 }, 5 };
  box *b = new box { { 6 } };
  box *c = new box ();
  box *d = new box;
  none *e = new none {};
  d->kind = 9;
  int r = a->at.x + a->at.y + a->side[0] + a->side[1] + a->kind + b->at.x + b->at.y + b->side[1] + c->kind + d->kind;
  // (sizeof *e, g++'s 1, is tests/known/emptysize's: ttpc's 0 until the empty class is 1 byte)
  printf ("%d %d\n", r, e != 0);
  delete a; delete b; delete c; delete d; delete e;
  return r;
}
