/* __builtin_prefetch, gcc's hint (OpenSSL's hashtable.c ossl_ht_get: csema
   "not yet: the builtin"): nothing done but its address's effects, of one,
   two and three arguments, in a loop and as an expression statement.
   Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
   software under the GNU General Public License, version 3; no warranty.  */
#include <stdio.h>
static int a[8] = { 1, 2, 3, 4, 5, 6, 7, 8 };
static int n;
static int *next (int *p) { n++; return p + 1; }
int main (void)
{
  int s = 0, i, *p = a;
  for (i = 0; i < 8; i++) {
    __builtin_prefetch (&a[i + 1 < 8 ? i + 1 : i]);
    __builtin_prefetch (a + i, 0);
    __builtin_prefetch (a + i, 1, 3);
    s += a[i];
  }
  __builtin_prefetch (p = next (p));
  printf ("%d %d %d\n", s, n, *p);
  return 0;
}
