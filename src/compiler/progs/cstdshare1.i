typedef struct impl *list_t;
struct impl { long x; long y; };
static long get (list_t l) { return l->y; }
long get1 (void) { static struct impl s = { 1, 2 }; return get (&s); }
