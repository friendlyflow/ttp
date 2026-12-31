// virtual bases (Q22, batch 3, step (c)): W's constructor and destructor call a virtual function while the most derived
// class builds and destroys its virtual base (W's own runs: the vptr W's), noscroll's while its part is built (its
// override, through the construction vtable's virtual thunk); W's constructor reached with the static offset before the
// vptr is set; as g++'s
extern "C" int printf (const char *, ...);
struct W {
  int w;
  W () : w (1) { printf ("W () %d %d\n", f (), this->g (3)); }
  virtual ~W () { printf ("~W () %d %d\n", f (), g (4)); }
  virtual int f () { return w * 10; }
  virtual int g (int k) { return w + k; }
};
struct noscroll : virtual W {
  int ns;
  noscroll () : ns (2) { W *p = this; printf ("noscroll () %d %d %d\n", f (), p->f (), p->g (5)); }
  ~noscroll () { W *p = this; printf ("~noscroll () %d %d\n", f (), p->g (6)); }
  int f () override { return ns * 100 + w; }
};
struct nobox : virtual W { int nb; nobox () : nb (3) { W *p = this; printf ("nobox () %d\n", p->g (7)); } int g (int k) override { return nb * 1000 + k + w; } };
struct cmd : noscroll, nobox {
  int cm;
  cmd () : cm (4) { W *p = this; printf ("cmd () %d %d\n", p->f (), p->g (8)); }
  ~cmd () { W *p = this; printf ("~cmd () %d %d\n", p->f (), p->g (9)); }
};
int main ()
{
  { cmd c; }
  { noscroll n; }
  W *p = new cmd; delete p;
  return 0;
}
