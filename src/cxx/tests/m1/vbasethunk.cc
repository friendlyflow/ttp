// virtual bases, step (c) (Q22, batch 3): the vcall offsets and the virtual thunks: an override of a virtual base's
// function by a base part, called through the virtual base while the object is a further derived class and from a
// constructor while the part is built (its construction vtable), with arguments; a virtual base's function called
// through a class that holds it; gdb's tui shape: mixins over one virtual base, each overriding other functions, the
// destructor deleted through the virtual base (a deleting virtual thunk); as g++'s
extern "C" int printf (const char *, ...);
static int trail;
struct W {
  int id;
  W () : id (1) {}
  virtual ~W () { trail = trail * 10 + 1; }
  virtual int scroll (int n) { return id * 100 + n; }
  virtual int box () { return id; }
  virtual int visible () { return 0; }
  virtual long sum (long a, int b, char c) { return a + b + c + id; }
};
struct noscroll : virtual W {
  int ns;
  noscroll () : ns (2) { W *p = this; printf ("noscroll %d %d\n", p->scroll (5), p->box ()); }
  int scroll (int n) override { return ns * 1000 + n + id; }
};
struct nobox : virtual W {
  int nb;
  nobox () : nb (3) { W *p = this; printf ("nobox %d %d\n", p->box (), p->scroll (6)); }
  int box () override { return nb * 10 + id; }
  long sum (long a, int b, char c) override { return a * b + c + nb; }
};
struct always : virtual W {
  int av;
  always () : av (4) {}
  int visible () override { return av; }
  ~always () { trail = trail * 10 + 4; }
};
struct cmd : noscroll, nobox, always {
  int cm;
  cmd () : cm (9) { W *p = this; printf ("cmd %d %d %d\n", p->scroll (7), p->box (), p->visible ()); }
  ~cmd () { trail = trail * 10 + 9; }
};
struct A { int a; A () : a (7) {} virtual int f () { return a; } };
struct C : virtual A {
  int c;
  C () : c (3) { A *p = this; printf ("%d\n", p->f ()); }
  int f () override { return c * 10 + a; }
};
struct D : C { int d; D () : d (5) {} };
struct E : C { int e; };
struct F : C, virtual A { int g; F () : g (6) {} };
int main ()
{
  {
    D d; A *p = &d; E e; A *q = &e; F f; A *r = &f;
    printf ("%d %d %d %d\n", p->f (), q->f (), r->f (), f.a);
  }
  {
    cmd c; W *w = &c;
    printf ("%d %d %d %ld\n", w->scroll (8), w->box (), w->visible (), w->sum (10, 4, 'a'));
    noscroll *n = &c; nobox *b = &c;
    printf ("%d %d %d\n", n->box (), b->scroll (9), b->visible ());
  }
  printf ("%d\n", trail);
  trail = 0;
  W *h = new cmd;
  delete h;
  printf ("%d\n", trail);
  return 0;
}
