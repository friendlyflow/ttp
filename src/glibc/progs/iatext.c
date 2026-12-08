/* Copyright (C) 2026 Nico Verrijdt
   This file is part of ttp. It is free software: you can redistribute it
   and/or modify it under the terms of the GNU General Public License as
   published by the Free Software Foundation, version 3 of the License.
   It comes with no warranty. See the file LICENSE for the full text.  */
/* iatext.c: an always_inline wrapper of a glibc function (as fortify's fprintf), its char * argument a call
   without arguments or *pp++: csema's temporary __ia_N took the leaf name for text (coreutils' error () printed
   "getprogname: "); gcc prints prog, a, b, then 4 */
#include <stdio.h>
#include <stdlib.h>
static char *name (void) { return "prog"; }
static int len (void) { return 4; }
static char *names[] = { "a", "b" };
extern __inline __attribute__ ((__always_inline__, __gnu_inline__)) int
puts (const char *s)
{
  return fputs (s, stdout) < 0 ? -1 : fputc ('\n', stdout);
}
extern __inline __attribute__ ((__always_inline__, __gnu_inline__)) int
abs (int c)
{
  return printf ("%d\n", c);
}
int main (void)
{
  char **pp = names;
  puts (name ());
  puts (*pp++);
  puts (*pp);
  abs (len ());
  return 0;
}
