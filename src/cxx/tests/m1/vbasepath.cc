// virtual bases (Q22, batch 3, step (c)): every way from a class to its virtual base where the object is that class alone
// and where it is a part of a further derived class (W elsewhere from it): through a noscroll * that points into a cmd
// and one that points to a plain noscroll, a field of W read and written, W's methods called (virtual and not), a
// conversion to W *, a reference to W, casts to W *, a method of W called without a name in noscroll's own method, delete
// through noscroll *; as g++'s
extern "C" int printf (const char *, ...);
static int gone;
struct W {
  int w;
  W () : w (1) {}
  virtual ~W () { gone = gone * 10 + w % 10; }
  virtual int get () { return w * 2; }
  void set (int v) { w = v; }
  int plain () { return w + 100; }
};
struct other { long o1, o2, o3; other () : o1 (11), o2 (12), o3 (13) {} virtual int oget () { return (int) o2; } };
struct noscroll : virtual W {
  int ns;
  noscroll () : ns (2) {}
  int own () { set (ns + w); return get () + plain () + w; }
  int ownthis () { W *p = this; return p->w + this->w; }
};
struct cmd : other, noscroll {
  int cm[3];
  cmd () { cm[0] = 7; cm[1] = 8; cm[2] = 9; }
  ~cmd () { gone = gone * 10 + 9; }
};
static int run (noscroll *n, const char *what)
{
  int r0 = n->w;
  n->w = 40 + r0;
  n->set (n->w + 1);
  int r1 = n->get ();
  int r2 = n->plain ();
  W *p = n;
  W &r = *n;
  W *c1 = (W *) n;
  W *c2 = static_cast<W *> (n);
  r.w += 1;
  int r3 = p->w + c1->w + c2->w;
  int r4 = (p == c1) + (p == c2) + (&r == p);
  n->w = 3;
  int r5 = n->own ();
  int r6 = n->ownthis ();
  printf ("%s %d %d %d %d %d %d %d %d\n", what, r0, r1, r2, r3, r4, r5, r6, n->w);
  return n->w;
}
int main ()
{
  cmd c; noscroll s;
  int a = run (&c, "cmd");
  int b = run (&s, "noscroll");
  printf ("%d %d %ld %d %d\n", a, b, c.o3, c.cm[2], c.oget ());
  noscroll *h1 = new cmd; noscroll *h2 = new noscroll;
  h1->w = 5; h2->w = 6;
  int d1 = run (h1, "new cmd");
  int d2 = run (h2, "new noscroll");
  printf ("%d %d\n", d1, d2);
  gone = 0; delete h1; printf ("%d\n", gone);
  gone = 0; delete h2; printf ("%d\n", gone);
  return 0;
}
