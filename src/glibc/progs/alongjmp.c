/* Copyright (C) 2026 Nico Verrijdt
   This file is part of ttp. It is free software: you can redistribute it
   and/or modify it under the terms of the GNU General Public License as
   published by the Free Software Foundation, version 3 of the License.
   It comes with no warranty. See the file LICENSE for the full text.  */
/* alongjmp.c: alloca then longjmp out, 40 times 1 MiB: gcc's is freed by the jump (the stack pointer goes back); gcc prints done 40 */
#include <alloca.h>
#include <setjmp.h>
#include <stdio.h>
#include <string.h>
static jmp_buf jb;
__attribute__ ((noinline)) static void h (void) { char *p = alloca (1 << 20); memset (p, 1, 1 << 20); longjmp (jb, 1); }
int main (void)
{
  volatile int i = 0;
  setjmp (jb);
  if (i < 40) { i++; h (); }
  printf ("done %d\n", i);
  return 0;
}
