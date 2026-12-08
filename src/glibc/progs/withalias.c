/* Copyright (C) 2026 Nico Verrijdt
   This file is part of ttp. It is free software: you can redistribute it
   and/or modify it under the terms of the GNU General Public License as
   published by the Free Software Foundation, version 3 of the License.
   It comes with no warranty. See the file LICENSE for the full text.  */

/* A with naming an alias places the alias's target (fault 51, tests4's
   weakalias.c): pthread_create's unit names __pthread_mutex_trylock under
   with (its asm .globl), an alias of ___pthread_mutex_trylock, and
   mtx_trylock calls it weakly: only the with places it. ttpc placed the
   alias, not its target, and mtx_trylock called 0. gcc's 0.  */
#include <threads.h>
#include <pthread.h>
#include <stdio.h>
static void *f (void *a) { return a; }
int main (void) { pthread_t t; mtx_t m; pthread_create (&t, 0, f, 0); pthread_join (t, 0); mtx_init (&m, mtx_plain); printf ("%d\n", mtx_trylock (&m)); return 0; }
