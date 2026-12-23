typedef struct impl *list_t;
struct impl { long y; };
static long get (list_t l) { return l->y; }
long get2 (void) { static struct impl s = { 40 }; return get (&s); }
