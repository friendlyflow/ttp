// M1 (Q8, step A): copy and move, as the user chose them (1 y, 3 y): a copy or a move of an object is the call of the
// class's copy or move constructor where it happens (b / Buf const Buf & reference / a & address), of its copy or move
// assignment (b / operator= const Buf & reference / c & address); an object cast to its class's && is the move's
// argument ((Buf &&) a: d / Buf Buf && moved / a & address); a class with no copy members of its own, nor in its
// fields, keeps C's copy of its bytes (y: / Num / x, y / = / x); = delete is kept from every call (csema stops)
#include <stdio.h>
extern "C" { void *malloc (unsigned long); void free (void *); }
extern "C" { void *memcpy (void *, const void *, unsigned long); void *memset (void *, int, unsigned long); }

int copies = 0, moves = 0;
struct Buf {
  char *p;
  int n;
  Buf (int k) : p ((char *) malloc (k)), n (k) { memset (p, 'a', k); }
  Buf (const Buf &o) : p ((char *) malloc (o.n)), n (o.n) { memcpy (p, o.p, n); copies++; }   // the copy constructor
  Buf (Buf &&o) : p (o.p), n (o.n) { o.p = 0; o.n = 0; moves++; }                            // the move constructor
  Buf &operator= (const Buf &o)                                                               // the copy assignment
  { if (this != &o) { free (p); p = (char *) malloc (o.n); n = o.n; memcpy (p, o.p, n); } copies++; return *this; }
  Buf &operator= (Buf &&o) { free (p); p = o.p; n = o.n; o.p = 0; o.n = 0; moves++; return *this; }   // the move assignment
  ~Buf () { free (p); }
};
struct Num { int v; Num (int k) : v (k) { } };   // no copy members: C's copy of its bytes
struct Once {
  int v;
  Once (int k) : v (k) { }
  Once (const Once &) = delete;                  // Once b = o; stops csema (and g++)
  Once &operator= (const Once &) = delete;       // so does b = o;
};
Buf make (int k) { return Buf (k); }             // a class value: the result itself, no copy (C++17)
int main ()
{
  Buf a (3);
  Buf b = a;                    // the copy constructor: b / Buf const Buf & reference / a & address
  Buf c = make (4);             // no copy, no move: c: / Buf / (make / 4)
  b = c;                        // the copy assignment
  c = make (5);                 // the move assignment: make (5) is a temporary
  Buf d ((Buf &&) a);           // the move constructor (std::move (a)): a is left empty
  Buf e = (Buf &&) d;           // the move constructor
  e = (Buf &&) c;               // the move assignment
  Num x (7), y = x, z (x);      // C's copy: y: / Num / x, after x is built
  y = x;                        // C's assignment
  Once o (9);
  printf ("%d %d %d %d %d %d %d %d %d\n", a.n, b.n, c.n, d.n, e.n, x.v, y.v, z.v, o.v);
  printf ("%d %d %c\n", copies, moves, b.p[3]);
  return 0;
}
