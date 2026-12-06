/* Copyright (C) 2026 Nico Verrijdt
   This file is part of ttp. It is free software: you can redistribute it
   and/or modify it under the terms of the GNU General Public License as
   published by the Free Software Foundation, version 3 of the License.
   It comes with no warranty. See the file LICENSE for the full text.  */
/* allocadepth.c: tst-pthread-getattr's allocate_and_test: alloca (mem - target) from a local's address should end
   near target (gcc: a few bytes off); the old ttpc's was 136 MB below it on x86_64 ("wrote into the wrong page"); gcc prints near */
#include <stdio.h>
#include <alloca.h>
#include <stdint.h>
__attribute__ ((noinline)) static uintptr_t f (char *target)
{
  volatile char *mem = (char *) &mem;
  mem = alloca ((size_t) (mem - target));
  *mem = 42;
  return (uintptr_t) mem;
}
int main (void)
{
  char x;
  char *t = &x - 100000;
  long d = (long) ((char *) f (t) - t);
  printf ("%s\n", d > -4096 && d < 4096 ? "near" : "far");
  return 0;
}
