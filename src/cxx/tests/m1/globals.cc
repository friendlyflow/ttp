// M1 (Q2, the user's choice of 2026-12-07): globals of a class with a constructor, built before main in
// their order, destroyed after it in the reverse; a constructor's argument that is an expression with a
// call runs at program start (g: / F / (: / make / 1) in the tree)
#include <stdio.h>

struct F {
  int m_fd;
  F (int fd) : m_fd (fd) { printf ("F %d\n", fd); }
  ~F () { printf ("~F %d\n", m_fd); }
};
static int seven () { return 7; }
F a (seven ());
F b (seven () + 1);
F c (2);

int main ()
{
  printf ("main %d %d %d\n", a.m_fd, b.m_fd, c.m_fd);
  return a.m_fd - 7;
}
