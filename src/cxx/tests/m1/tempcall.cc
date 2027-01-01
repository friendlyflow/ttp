// tempcall: a call of a class's temporary at a statement's start, del () (p), as gdb's tui has it (cparse read del () as
// a declaration: expected a declarator); the temporary of a class without a constructor is value-initialized, all zero
#include <stdio.h>
struct del { void operator() (int *p) const { *p = *p + 1; } };
struct twice { int operator() (int a) const { return a * 2; } };
typedef del D;
// a class without fields of its own, with a base that has one, and one with both: all zero too
struct B { int k; };
struct E : B { int operator() (int a) const { return a + k; } };
struct F : B { int z; int operator() (int a) const { return a + k + z; } };
int main ()
{
  int x = 40;
  del () (&x);
  del () (&x);
  {
    // a local of the class's name: D () is still the class's temporary
    int del = 3;
    D () (&x);
    x = x + del;
  }
  printf ("%d %d %d %d\n", x, twice () (5), E () (4), F () (6));
  return x - 40;
}
