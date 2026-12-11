// M1 (Q5's 1B): a class's local is built by a call after its declaration and destroyed by calls at every
// exit of its block, newest first: a return (after its value is taken), break and continue out of nested
// blocks, a switch's break, a goto out of two blocks; a class with a destructor only; a local named returned
#include <stdio.h>

struct F {
  int m_fd;
  F (int fd) : m_fd (fd) { printf ("F %d\n", fd); }
  ~F () { printf ("~F %d\n", m_fd); }
  int get () const { return m_fd; }
};
struct D {
  int tag;
  ~D () { printf ("~D %d\n", tag); }
};

static int pick (int k)
{
  int returned = 1000;
  F a (1);
  {
    F b (2);
    D d;
    d.tag = 7;
    for (int i = 0; i < 3; i++) {
      F c (10 + i);
      if (i == k) return returned + a.get () + b.get () + c.get ();
      switch (i) {
      case 0: {
        F e (20);
        if (k == 5) break;
        printf ("case 0\n");
        break;
      }
      default:
        if (k == 6) goto out;
        continue;
      }
      printf ("after switch %d\n", i);
    }
  }
 out:
  returned = returned + 1;
  return returned;
}

int main ()
{
  int r = pick (0);
  printf ("pick 0: %d\n", r);
  r = pick (2);
  printf ("pick 2: %d\n", r);
  r = pick (6);
  printf ("pick 6: %d\n", r);
  r = pick (9);
  printf ("pick 9: %d\n", r);
  return 0;
}
