// stops, one definition: two units define struct P otherwise (C++'s one-definition rule)
// (odrunit/b.cc's P has other fields: C's way, each unit's own P, would give one class two layouts)
struct P { int a; };
int fa (P *p) { return p->a; }
int fb (void *);
int main () { P p; p.a = 4; long q[2] = { 5, 6 }; return fa (&p) + fb (q); }
