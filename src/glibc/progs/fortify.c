/* Copyright (C) 2026 Nico Verrijdt
   This file is part of ttp. It is free software: you can redistribute it
   and/or modify it under the terms of the GNU General Public License as
   published by the Free Software Foundation, version 3 of the License.
   It comes with no warranty. See the file LICENSE for the full text.  */

/* _FORTIFY_SOURCE's wrappers of bits/stdio2.h, always_inline gnu_inline
   functions over glibc's sprintf ... that call __builtin___sprintf_chk:
   gcc always inlines them, and so does csema write them, a unit's own
   function each (they were skipped: the plain sprintf was called, which
   does not override an overlapping buffer, libio's tst-sprintf-chk-ub).
   __builtin_object_size where the object is seen (an array, an element
   of one at a constant index), else what gcc gives knowing nothing.  */
#define _FORTIFY_SOURCE 2
/* (glibc's headers fortify only under optimization: gcc's build is -O2, the
   program's .i here takes no -O, whose option set predef has not yet) */
#ifndef __OPTIMIZE__
# define __OPTIMIZE__ 1
#endif
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

static __attribute__ ((noinline)) size_t
unknown (char *p, int type)
{
  return type ? __builtin_object_size (p, 2) : __builtin_object_size (p, 0);
}

static int
vs (char *b, const char *f, ...)
{
  va_list ap;
  int r;
  va_start (ap, f);
  r = vsprintf (b, f, ap);
  va_end (ap);
  return r;
}

int
main (void)
{
  char buf[8] = "AB";
  char b2[8] = "AB";
  char b3[16];
  sprintf (buf, "%sCD", buf);
  vs (b2, "%sCD", b2);
  snprintf (b3, sizeof b3, "%d-%s", 42, "x");
  printf ("sprintf %s, vsprintf %s, snprintf %s\n", buf, b2, b3);
  printf ("object size %zu %zu, unknown %zd %zu\n", __builtin_object_size (buf, 0),
          __builtin_object_size (&buf[2], 0), (ssize_t) unknown (buf, 0), unknown (buf, 1));
  return 0;
}
