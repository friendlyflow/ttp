// Q8's 4a (the user's "like g++"): a return of a class's object built in the result's place, the named return value,
// where g++ 16 builds it so (the same at -O0 and -O2): the function's first return returns a local by its name, and no
// later return inside that local's scope returns another value. Every other return of a local or a parameter moves it,
// of another object copies it; a prvalue is built in place. Each case's moves, copies and destructor calls are printed,
// so that a g++ that elides otherwise shows up here as a difference from tests/m1/nrvo.expect.
#include <stdio.h>
int mv = 0, cp = 0, dt = 0;
struct B { int n; B (int k) : n (k) { } B (const B &o) : n (o.n) { cp++; } B (B &&o) : n (o.n) { mv++; } ~B () { dt++; } };
// (a class with a destructor only: its copy is C's, but its named return value is not destroyed)
struct D { int n; D (int k) : n (k) { } ~D () { dt += 10; } };
B glob (40);
struct H { B b; H (int k) : b (k) { } };
B f1 (int k) { B t (k); return t; }                                          // elided
B f2 (int k) { B t (k); if (k > 3) return t; t.n++; return t; }             // elided at both
B f3 (int k) { B t (k), u (k + 1); if (k > 3) return t; return u; }          // two in one scope: both moved
B f4 (int k) { B t (k); if (k > 3) return t; return B (9); }                // a prvalue in t's scope: t moved
B f5 (int k) { if (k > 3) { B t (k); return t; } B u (2); return u; }       // u outside t's scope: t elided, u moved
B f6 (B p) { return p; }                                                     // a parameter: moved
B f7 (int k) { B t (k); B x (1); return t; }                                 // elided, x destroyed
B f8 (int k) { for (int i = 0; i < 3; i++) { B t (k + i); if (i == k) return t; } return B (0); }   // in a loop: elided
B f9 (int k) { B t (k); { B u (k + 1); if (k > 3) return u; } return t; }   // nested: u elided, t moved
B f10 (int k) { if (k > 3) { B t (k); return t; } return B (7); }           // elided; the prvalue built in place
B g1 (int k) { if (k > 3) return B (1); B t (k); return t; }                // the first return a prvalue: t moved
B g2 (int k) { B t (k); if (k > 3) return t; { B u (k + 1); if (k > 1) return u; } return t; }   // none elided
B g3 (int k) { B t (k); if (k > 3) return (t); return t; }                  // return (t): elided
B g4 (int k) { B t (k); B &r = t; if (k > 3) return r; return t; }          // a reference: copied; then t moved
B g5 (int k) { { B u (k + 1); if (k > 4) return u; } B t (k); return t; }   // u elided, t moved
B g6 (int k) { if (k > 3) { B t (k); return t; } else { B u (2); return u; } }   // t elided, u moved
B h1 (int k) { B t (k); return (B &&) t; }                                   // a cast: moved, no named return value
B h2 (int k) { if (k > 3) return glob; B t (k); return t; }                 // a global: copied; then t moved
B h3 (int k) { H h (k); return h.b; }                                        // a field: copied
B c1 (int k) { return f1 (k); }                                              // a call's result: built in the result
B c2 (int k) { B t = f1 (k); t.n++; return t; }                              // elided, built by the call
B c3 (int k) { B t (k); return B (t.n + 1); }                                // a prvalue past a local: built in place
B c4 (int k) { B t (k); if (k > 3) return f1 (k + 1); return t; }            // t moved, the call built in the result
D d1 (int k) { D t (k); return t; }                                          // elided: t not destroyed here
D d2 (int k) { D t (k), u (k + 1); if (k > 3) return t; return u; }          // copied as C copies, both destroyed
#define T(e) { mv = cp = dt = 0; { B r = e; printf ("%s n=%d mv=%d cp=%d dt=%d\n", #e, r.n, mv, cp, dt); } printf ("  dt=%d\n", dt); }
#define TD(e) { mv = cp = dt = 0; { D r = e; printf ("%s n=%d dt=%d\n", #e, r.n, dt); } printf ("  dt=%d\n", dt); }
int main ()
{
  T (f1 (5)) T (f2 (5)) T (f2 (2)) T (f3 (5)) T (f3 (2)) T (f4 (5)) T (f4 (2)) T (f5 (5)) T (f5 (2))
  T (f6 (B (4))) T (f7 (5)) T (f8 (1)) T (f9 (5)) T (f9 (2)) T (f10 (5)) T (f10 (2))
  T (g1 (5)) T (g1 (2)) T (g2 (5)) T (g2 (2)) T (g2 (1)) T (g3 (5)) T (g3 (2)) T (g4 (5)) T (g4 (2))
  T (g5 (5)) T (g5 (2)) T (g6 (5)) T (g6 (2)) T (h1 (3)) T (h2 (5)) T (h2 (2)) T (h3 (6))
  T (c1 (3)) T (c2 (3)) T (c3 (3)) T (c4 (5)) T (c4 (2))
  TD (d1 (5)) TD (d2 (5)) TD (d2 (2))
  return 0;
}
