// M1 (Q3, the master's: no silent deviation): a condition's temporaries are destroyed right after its
// value is taken, before the body (each round of a loop), in if, while, for, do while and switch
#include <stdio.h>

struct F {
  int m_fd;
  F (int fd) : m_fd (fd) { printf ("F %d\n", fd); }
  ~F () { printf ("~F %d\n", m_fd); }
  int get () const { return m_fd; }
};
static F make (int fd) { return F (fd); }

int main ()
{
  int i = 0, j, k = 0;
  if (make (1).get () == 1) printf ("if body\n");
  while (make (10 + i).get () < 12) { printf ("while body %d\n", i); i++; }
  for (j = 0; make (20 + j).get () < 21; j++) printf ("for body %d\n", j);
  do { printf ("do body %d\n", k); k++; } while (make (30 + k).get () < 32);
  switch (make (40).get ()) { case 40: printf ("case 40\n"); break; default: break; }
  return 0;
}
