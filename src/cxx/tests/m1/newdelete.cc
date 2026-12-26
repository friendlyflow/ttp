// M1 (Q10, the user's "b" of 2026-12-16): new and delete have words of their own and ttpc makes the calls: the
// operator new or delete (a class's own, Pool::operator new, the user's (a); else the global one, the C++ runtime's
// of M1: malloc and free), the constructor or the destructor, delete's null check, new array's count before the
// array (a class with a destructor; arm's the element's size and the count), new in's object built in place
#include <stdio.h>
#include <stdlib.h>
inline void *operator new (size_t, void *p) noexcept { return p; }   // <new>'s placement form (<new> needs classes M2 has)
struct Buf {
  int n;
  Buf (int k) : n (k) { printf ("Buf %d\n", n); }
  Buf () : n (-1) { printf ("Buf ()\n"); }
  ~Buf () { printf ("~Buf %d\n", n); }
};
struct Pool {                         // a class's own operator new and delete (static members, always)
  int v[2];
  void *operator new (size_t sz) { printf ("Pool new %d\n", (int) sz); return malloc (sz); }
  void operator delete (void *p) { printf ("Pool delete\n"); free (p); }
};
struct Pt { int x, y; };
int main ()
{
  int m = 3;
  int *i = new int (5);               // operator new (4), then 5 stored in it
  Buf *b = new Buf (7);               // operator new (4), then Buf (7) built in it
  Buf *a = new Buf[3] { 1, 2 };       // operator new[] (8 + 12): the count 3 before the array; a[2] by Buf ()
  int *z = new int[4] ();             // operator new[] (16), no count before it, zeroed by ()
  Pt **pp = new Pt *[m];              // a count that is no constant
  Pool *p = new Pool;                 // Pool::operator new (8)
  alignas (Buf) char place[sizeof (Buf)];
  Buf *q = new (place) Buf (9);       // built in place, nothing allocated
  Buf *none = 0;
  pp[2] = new Pt;
  pp[2]->y = 6;
  p->v[1] = 8;
  printf ("%d %d %d %d %d %d %d %d\n", *i, b->n, a[1].n, a[2].n, z[3], q->n, pp[2]->y, p->v[1]);
  delete i;                           // operator delete (i)
  delete b;                           // ~Buf, then operator delete (b)
  delete[] a;                         // ~Buf of a[2], a[1], a[0] (the count read before a), then operator delete[]
  delete[] z;
  delete pp[2];
  delete[] pp;
  delete p;                           // Pool::operator delete
  q->~Buf ();                         // new in's object: its destructor called by hand, nothing freed
  delete none;                        // nothing: the address is 0
  return 0;
}
