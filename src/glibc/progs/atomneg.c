/* Copyright (C) 2026 Nico Verrijdt
   This file is part of ttp. It is free software: you can redistribute it
   and/or modify it under the terms of the GNU General Public License as
   published by the Free Software Foundation, version 3 of the License.
   It comes with no warranty. See the file LICENSE for the full text.  */
/* atomneg.c: an unsigned atomic's value compared with a negative int (fault 56: glibc's start_thread,
   atomic_exchange_acquire (&pd->setxid_futex, 0) == -2, was false on 64-bit targets: its futex_wake was
   left out, and setgroups with a second thread waited for ever); gcc prints 1 1 1 1 */
#include <stdio.h>
static unsigned int u = -2;
static unsigned int get (unsigned int *p) { return *p; }
int main (void)
{
  int a = ({ _Static_assert (1, "x"); __atomic_exchange_n (&u, 0, 2); }) == -2;
  __atomic_fetch_sub (&u, 1, 2);
  int b = __atomic_load_n (&u, 2) == -1;
  u = -2;
  int c = ({ _Static_assert (1, "x"); get (&u); }) == -2;
  int d = __atomic_fetch_add (&u, 1, 2) == -2;
  printf ("%d %d %d %d\n", a, b, c, d);
  return 0;
}
