// M1 (Q5, the user's choices of 2026-12-11): an overload's integer types are named by C++'s words on every target
// (f unsigned long, f unsigned long long, f signed char, f unsigned int); a parameter of a function's address spells
// its function type out, its result, then its parameters in parentheses (apply int (int int) * pointer int)
#include <stdio.h>

static int plus (int a, int b) { return a + b; }
static int neg (int a) { return -a; }
static const char *name (int k) { return k ? "one" : "zero"; }
static int say (const char *s, int n) { return s[0] + n; }
static int pr (const char *f, ...) { return f[1]; }
static void none (void) { printf ("none\n"); }

int apply (int (*f) (int, int), int x) { return f (x, x); }
int apply (int (*f) (int), int x) { return f (x); }
int apply (const char *(*f) (int)) { return f (1)[0]; }
int apply (int (*f) (const char *, int)) { return f ("a", 2); }
int apply (int (*f) (const char *, ...)) { return f ("ab", 2); }
int apply (void (*f) (void)) { f (); return 5; }

int f (unsigned long a) { return 1; }
int f (unsigned long long a) { return 2; }
int f (signed char a) { return 3; }
int f (unsigned a) { return 4; }
int f (char a) { return 5; }
int f (unsigned char a) { return 6; }
int f (short a) { return 7; }
int f (long long a) { return 8; }

int main ()
{
  printf ("apply %d %d %d %d %d %d\n", apply (plus, 3), apply (neg, 4), apply (name), apply (say), apply (pr), apply (none));
  printf ("f %d %d %d %d %d %d %d %d\n", f (1UL), f (1ULL), f ((signed char) 1), f (1U), f ('c'), f ((unsigned char) 1), f ((short) 1), f (1LL));
  return 0;
}
