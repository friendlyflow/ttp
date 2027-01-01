// consteval: libstdc++'s std::__is_constant_evaluated (__builtin_is_constant_evaluated), as its inline
// type_info::operator== calls it: 0 in a function's code, the path for a program that runs (csema stopped on the builtin)
#include <stdio.h>
#include <bits/c++config.h>  // (std::__is_constant_evaluated; <type_traits> is templates, M3)
static int pick (int a)
{
  if (std::__is_constant_evaluated ()) return -1;
  return a * 2;
}
int main ()
{
  int r = pick (21);
  printf ("%d %d\n", r, (int) std::__is_constant_evaluated ());
  return r - 40;
}
