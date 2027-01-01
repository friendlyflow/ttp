struct P { long a; long b; };
int fb (void *v) { P *p = (P *) v; return (int) (p->a + p->b); }
