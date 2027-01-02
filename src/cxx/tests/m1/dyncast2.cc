// dyncast2: dynamic_cast's value compared with 0 both ways round and kept in a variable (batch 4 item 3)
struct A { virtual ~A () { } int a = 5; };
struct S1 : A { int s = 13; };
int main () { A *pa = new S1; int r = static_cast<S1 *> (pa) != 0; S1 *d = dynamic_cast<S1 *> (pa); int q = d != 0; int w = 0 != dynamic_cast<S1 *> (pa); return r + 2 * q + 4 * w; }
