/* Copyright (C) 2026 Nico Verrijdt
   This file is part of ttp. It is free software: you can redistribute it
   and/or modify it under the terms of the GNU General Public License as
   published by the Free Software Foundation, version 3 of the License.
   It comes with no warranty. See the file LICENSE for the full text.  */
/* idxswap.c: C's i[p], the index before the array or pointer (bash's parse_dparen,
   compoundcmd_top[compoundcmd_lineno].lineno): read, written, its address, in a global's
   initializer; gcc prints 7 9 30 4 2 c */
#include <stdio.h>
struct tok { int lineno; int token; };
static struct tok lin[4] = { { 5, 1 }, { 7, 2 }, { 9, 3 }, { 11, 4 } };
static int top = 1;
static int nums[3] = { 10, 20, 30 };
static int *gp = &2[nums];
int main (void)
{
  int *p = nums;
  const char *s = "abc";
  int a = top[lin].lineno;
  (top + 1)[lin].token = 9;
  printf ("%d %d %d %d %d %c\n", a, lin[2].token, *gp, (int) (&3[lin] - lin) + 1, 1[p] / 10, 2[s]);
  return 0;
}
