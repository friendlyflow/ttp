/* Copyright (C) 2026 Nico Verrijdt
   This file is part of ttp. It is free software: you can redistribute it
   and/or modify it under the terms of the GNU General Public License as
   published by the Free Software Foundation, version 3 of the License.
   It comes with no warranty. See the file LICENSE for the full text.  */

/* A thread local of a struct whose field is aligned to 512 (fault 46,
   tests4's tlsalign.c): &s.b at a multiple of 512 in main and in a
   thread. ttpc aligned the TLS image to 64 on every target (PT_TLS's
   p_align, and on aarch64 and arm the image's place after the thread
   pointer); now to its largest thread local.  */
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
struct big { char a; char b __attribute__ ((aligned (512))); };
static __thread struct big s;
static void *
check (void *arg)
{
  printf ("%s: s.b %s\n", (char *) arg, ((uintptr_t) &s.b) % 512 == 0 ? "aligned to 512" : "NOT aligned to 512");
  return NULL;
}
int
main (void)
{
  pthread_t t;
  check ("main");
  pthread_create (&t, NULL, check, "thread");
  pthread_join (t, NULL);
  return 0;
}
