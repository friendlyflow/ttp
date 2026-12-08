/* Copyright (C) 2026 Nico Verrijdt
   This file is part of ttp. It is free software: you can redistribute it
   and/or modify it under the terms of the GNU General Public License as
   published by the Free Software Foundation, version 3 of the License.
   It comes with no warranty. See the file LICENSE for the full text.  */
/* athreads.c: two threads alloca at once, B's buffer must stay B's while A returns and allocas more (fault 53:
   the shared page's one alloca region was not per thread); gcc prints ok */
#include <alloca.h>
#include <pthread.h>
#include <stdio.h>
#include <string.h>
static pthread_barrier_t bar;
static int bad;
__attribute__ ((noinline)) static void a1 (void) { char *p = alloca (16); memset (p, 'a', 16); pthread_barrier_wait (&bar); }
__attribute__ ((noinline)) static void a2 (void) { char *p = alloca (8192); memset (p, 'A', 8192); pthread_barrier_wait (&bar); pthread_barrier_wait (&bar); }
static void *ta (void *x) { a1 (); a2 (); return x; }
__attribute__ ((noinline)) static void b1 (void)
{
  char *p = alloca (4096);
  int i;
  pthread_barrier_wait (&bar);
  memset (p, 'B', 4096);
  pthread_barrier_wait (&bar);
  pthread_barrier_wait (&bar);
  for (i = 0; i < 4096; i++) if (p[i] != 'B') bad = 1;
}
static void *tb (void *x) { b1 (); return x; }
int main (void)
{
  pthread_t a, b;
  pthread_barrier_init (&bar, 0, 2);
  pthread_create (&a, 0, ta, 0);
  pthread_create (&b, 0, tb, 0);
  pthread_join (a, 0);
  pthread_join (b, 0);
  printf ("%s\n", bad ? "B's alloca overwritten" : "ok");
  return 0;
}
