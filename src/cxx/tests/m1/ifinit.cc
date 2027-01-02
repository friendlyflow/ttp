// C++17's if and switch with an init statement (M3 step 2): the init's names seen in the condition, both branches and
// the cases, and gone after; static_assert as a statement
#include <cstdio>
static int next (int *p) { return ++*p; }
int main ()
{
  int k = 4, n = 0;
  if (int v = next (&n); v > 1) printf ("big %d\n", v);
  else printf ("small %d\n", v);
  if (int v = next (&n); v > 1) printf ("big %d\n", v);
  else printf ("small %d\n", v);
  switch (int w = k * 2; w) {
  case 8: printf ("eight %d\n", w); break;
  default: printf ("other %d\n", w);
  }
  if (k = 7; k > 5) static_assert (sizeof (int) == 4, "int");
  printf ("k %d n %d\n", k, n);
  return 0;
}
