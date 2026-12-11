/* Copyright (C) 2026 Nico Verrijdt
   This file is part of ttp. It is free software: you can redistribute it
   and/or modify it under the terms of the GNU General Public License as
   published by the Free Software Foundation, version 3 of the License.
   It comes with no warranty. See the file LICENSE for the full text.  */

/* What csema did not take in tests4's round 18: a variable-length array
   counted by a field, of a record and through a pointer, char
   buf[attr.mq_msgsize] (rt's tst-mqueue3 fct).  */
#include <stdio.h>
#include <string.h>

struct attr
{
  long n;
  long m;
};

static int
f (struct attr *p)
{
  struct attr a = *p;
  char buf[a.n];
  char buf2[p->m + 1];
  memset (buf, 'x', sizeof buf);
  return (int) (sizeof buf + sizeof buf2) + buf[a.n - 1];
}

int
main (void)
{
  struct attr a = { 5, 7 };
  printf ("%d\n", f (&a));
  return 0;
}
