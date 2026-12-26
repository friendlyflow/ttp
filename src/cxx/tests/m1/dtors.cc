// M1 (Q3): where destructors run: every exit of a block (end, return, break, continue,
// goto), temporaries at the end of their full expression, conditional ones only if made
#include <stdio.h>

struct F {
  int m_fd;
  F (int fd) : m_fd (fd) { printf ("F %d\n", fd); }
  ~F () { printf ("~F %d\n", m_fd); }
  int get () const { return m_fd; }
};
static F make (int fd) { return F (fd); }

static int use (int k)
{
  F f (100 + k);
  if (k == 0) return 1;
  for (int i = 0; i < k; i++) {
    F g (200 + i);
    if (i == 1) continue;
    if (i == 2) break;
    printf ("round %d\n", i);
  }
  {
    F h (300);
    if (k > 3) goto out;
    printf ("no goto\n");
  }
 out:
  int n = make (4).get () + make (5).get ();
  int m = k > 1 ? make (6).get () : 0;
  printf ("n %d m %d\n", n, m);
  return n + m;
}

int main ()
{
  int a = use (0), b = use (1), c = use (5);
  printf ("%d %d %d\n", a, b, c);
  return 0;
}
