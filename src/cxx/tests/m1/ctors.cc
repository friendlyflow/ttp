// M1 (Q2): constructors (init lists, declaration order, default member initializers),
// destructors (fields' after the body), declarations that run a constructor, a global object
#include <stdio.h>

struct F {
  int m_fd;
  int m_uses = 7;
  F (int fd) : m_fd (fd) { printf ("F %d (uses %d)\n", m_fd, m_uses); }
  ~F () { printf ("~F %d\n", m_fd); }
  int get () const { return m_fd + m_uses; }
};
struct G {
  F a, b;
  int tag;
  G () : b (2), a (1) { tag = 3; printf ("G\n"); }
  ~G () { printf ("~G %d\n", tag); }
};
F global (9);

static int use ()
{
  F f (3);
  G g;
  F h = 4;
  return f.m_fd + g.b.m_fd + h.get ();
}

int main ()
{
  printf ("main, global %d\n", global.m_fd);
  int r = use ();
  printf ("use %d\n", r);
  return r;
}
