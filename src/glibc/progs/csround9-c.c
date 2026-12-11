/* Copyright (C) 2026 Nico Verrijdt
   This file is part of ttp. It is free software: you can redistribute it
   and/or modify it under the terms of the GNU General Public License as
   published by the Free Software Foundation, version 3 of the License.
   It comes with no warranty. See the file LICENSE for the full text.  */
/* csround9's c, an archive member: twin defined plainly, as
   timespec-sub.c's timespec_sub; and a record of its own named as the
   tree's __mbstate_t, its anonymous member __value of other fields than
   the tree's __mbstate_t __value (no header here names __mbstate_t).  */
typedef struct { long long big; union { double d; char c[8]; } __value; } __mbstate_t;

int
twin (int x)
{
  return x + 1;
}

int
mb_value (void)
{
  __mbstate_t m = { 5, { .c = "ab" } };
  return m.__value.c[1] + (int) m.big;
}
