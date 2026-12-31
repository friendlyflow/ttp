// thunks for a base inside a later base: the offsets added up (W at 8 in Y, Y at 16 in P), an override in P and one in Y
// that P keeps (Y's own thunk in P's group for W), and Y's primary base Z, whose group is Y's
#include <stdio.h>
struct X { long x; X () : x (1) {} virtual int fx () { return 10; } virtual ~X () {} };
struct Z { long z; Z () : z (2) {} virtual int fz () { return 20; } virtual ~Z () {} };
struct W { long w; W () : w (3) {} virtual int fw () { return 30; } virtual int gw () { return 31; } virtual ~W () {} };
struct Y : Z, W { long y; Y () : y (4) {} int gw () override { return (int) (y * 100 + w); } };
struct P : X, Y {
  long p;
  P () : p (5) {}
  int fw () override { return (int) (p * 1000 + x * 100 + z * 10 + w); }
  int fz () override { return (int) (p * 10 + y); }
};
static int died;
struct Q : P { ~Q () override { died = (int) p; } };
int main ()
{
  P o;
  W *w = &o;
  Y *y = &o;
  Z *z = &o;
  int off = (int) ((char *) w - (char *) &o), offy = (int) ((char *) y - (char *) &o);
  printf ("%d %d %d %d %d %d\n", w->fw (), w->gw (), z->fz (), y->fw (), y->gw (), off == offy + (int) sizeof (Z) && offy > 0);
  W *q = new Q;
  q->fw ();
  delete q;
  printf ("%d\n", died);
  return 0;
}
