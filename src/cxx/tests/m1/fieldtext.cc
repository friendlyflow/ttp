// fieldtext: in a method a member named alone after a char cast is that member, not a text (F-49): a field, a base's
// field, a static member, a method and a static method, under char, signed char and unsigned char; a nested class's
// method too; a text that equals a field's name ('v', "v", "name") stays a text, and a char * field is its value
#include <stdio.h>
struct B { int w; char bc; };
struct Rec : B {
  int v; char c; const char *name; static int n; static char sc;
  struct In { int q; char get () const { return (char) q; } };
  int m () const { return 5; }
  static int sm () { return 6; }
  static char st () { return (char) n; }
  void show () const
  {
    char a = (char) v, b = 'v', d = c, e = (char) w, f = bc, g = (char) n, h = sc, k = (char) m (), l = (char) sm ();
    signed char i = (signed char) v; unsigned char j = (unsigned char) w;
    const char *s = "v", *t = name, *u = "name";
    printf ("%d %d %d %d %d %d %d %d %d %d %d %d\n", a, b, d, e, f, g, h, k, l, i, j, st ());
    printf ("%s %s %s %s %s\n", s, t, u, "v", "c");
  }
};
int Rec::n = 7; char Rec::sc = 8;
int main () { Rec s; s.v = 1; s.c = 2; s.w = 3; s.bc = 4; s.name = "nm"; s.show (); Rec::In x; x.q = 9; printf ("%d\n", x.get ()); return 0; }
