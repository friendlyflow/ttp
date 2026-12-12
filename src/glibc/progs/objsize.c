/* Copyright (C) 2026 Nico Verrijdt
   This file is part of ttp. It is free software: you can redistribute it
   and/or modify it under the terms of the GNU General Public License as
   published by the Free Software Foundation, version 3 of the License.
   It comes with no warranty. See the file LICENSE for the full text.  */

/* gcc's __builtin_object_size in the forms of debug's tst-fortify, which
   csema answered (size_t) -1 to, so that no overflow was caught: an array
   plus a constant, a member array (the whole variable's rest for type 0,
   the member's for type 1), a member plus a constant, & of an element, &
   of a record.  */
#include <stdio.h>
#include <wchar.h>
#define O 0

struct A { char buf1[9]; char buf2[1]; } a;
char buf[10];
wchar_t wbuf[10];

int
main (void)
{
  char lbuf[12];
  struct A la;
  printf ("%zu %zu %zu %zu\n", __builtin_object_size (buf + 1, 0),
	  __builtin_object_size (buf + 9, 1), __builtin_object_size (wbuf + 8, 0),
	  __builtin_object_size (&buf[3], 1));
  printf ("%zu %zu %zu %zu\n", __builtin_object_size (a.buf1, 0),
	  __builtin_object_size (a.buf1, 1),
	  __builtin_object_size (a.buf1 + (O + 6), 0),
	  __builtin_object_size (a.buf1 + (O + 6), 1));
  printf ("%zu %zu %zu %zu\n", __builtin_object_size (lbuf + 4, 0),
	  __builtin_object_size (la.buf2, 1), __builtin_object_size (&la.buf1[2], 1),
	  __builtin_object_size (&la, 0));
  return 0;
}
