// classes with bases (batch 3, found with step (d)'s streams): a member operator of a base found through the derived
// class (where the class declares none of that name; one it declares hides the base's), nullptr as the argument of
// one of two overloads (C++'s null pointer conversion), a char local and a u8 one given a member's value in a method; as g++'s
extern "C" int printf (const char *, ...);
struct sb { int k; };
struct O {
  int n = 0; char tag = 'o'; unsigned char small = 200;
  O &operator<< (int v) { n += v; return *this; }
  O &operator<< (const char *s) { while (*s) n += *s++; return *this; }
  int operator[] (int i) const { return n + i; }
  O (sb *b) : n (b ? b->k : -1) {}
  O () {}
  char t () const { char c = tag; unsigned char u = small; return (char) (c + (u > 100)); }
};
struct S : O { S () : O (nullptr) {} };
struct H : O { int h = 0; H &operator<< (int v) { h += v; return *this; } };
static int f (sb *b) { return b ? b->k : 7; }
static int f () { return 5; }
int main ()
{
  S s; s << 3 << "a";
  H h; h << 4;
  sb x = { 11 }; O o (&x);
  printf ("%d %d %d %d %d %d %c %d\n", s.n, s[2], h.h, h.n, o.n, f (nullptr) + f (), s.t (), f (&x));
  return 0;
}
