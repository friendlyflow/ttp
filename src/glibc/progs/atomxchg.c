/* Copyright (C) 2026 Nico Verrijdt
   This file is part of ttp. It is free software: you can redistribute it
   and/or modify it under the terms of the GNU General Public License as
   published by the Free Software Foundation, version 3 of the License.
   It comes with no warranty. See the file LICENSE for the full text.  */
/* atomxchg.c: gcc's generic __atomic_exchange, by address (stdatomic.h's atomic_exchange_explicit:
   curl's curl_simple_lock_lock, of an atomic_bool), of 1, 2, 4 and 8 bytes; gcc prints 0 1 7 9 5 6 1 1 */
#include <stdio.h>
#include <stdatomic.h>
#include <stdbool.h>
static atomic_bool lock;
static _Atomic short s = 7;
static int i = 5;
static long l = 1;
int main (void)
{
  bool was = atomic_exchange_explicit (&lock, true, memory_order_acquire);
  bool now = atomic_load (&lock);
  short olds = atomic_exchange (&s, 9);
  int v = 6, oldi;
  __atomic_exchange (&i, &v, &oldi, __ATOMIC_SEQ_CST);
  long w = 2, oldl;
  __atomic_exchange (&l, &w, &oldl, __ATOMIC_RELAXED);
  printf ("%d %d %d %d %d %d %ld %d\n", was, now, olds, s, oldi, i, oldl, l == 2);
  return 0;
}
