/* Copyright (C) 2026 Nico Verrijdt
   This file is part of ttp. It is free software: you can redistribute it
   and/or modify it under the terms of the GNU General Public License as
   published by the Free Software Foundation, version 3 of the License.
   It comes with no warranty. See the file LICENSE for the full text.  */

/* An atomic load of an unsigned type as wide as the target's word, then
   shifted right (fault 52, tests4's atomshr.c: tst-sem15's
   __new_sem_getvalue, atomic_load_relaxed (&isem->value) >> SEM_VALUE_SHIFT
   of an unsigned int 0xfffffffe): a logical shift, gcc's 2147483647. csema
   wrote the __atomic_load_4 call of an unsigned type as it is, and ttpc
   takes an asm function's value for a signed word: arm's -1; a 64-bit
   target's u64 of 2^63 the same, its >> 63 -1.  */
#include <stdio.h>
struct s { unsigned int v; };
int main (void)
{
  struct s x = { 0xfffffffeu };
  volatile unsigned int y = 0xfffffffeu;
  unsigned long long z = 1ULL << 63;
  int a = __atomic_load_n (&x.v, __ATOMIC_RELAXED) >> 1;
  int b = y >> 1;
  int c = (int) (__atomic_load_n (&z, __ATOMIC_RELAXED) >> 63);
  unsigned int d = __atomic_exchange_n (&x.v, 0xfffffff0u, __ATOMIC_RELAXED) >> 4;
  printf ("%d %d %d %u\n", a, b, c, d);
  return 0;
}
