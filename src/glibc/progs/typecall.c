/* Copyright (C) 2026 Nico Verrijdt
   This file is part of ttp. It is free software: you can redistribute it
   and/or modify it under the terms of the GNU General Public License as
   published by the Free Software Foundation, version 3 of the License.
   It comes with no warranty. See the file LICENSE for the full text.  */

/* A parameter and locals named as a type (typedef int action) are action'
   (typelocal), and so is each use: a call through the parameter or a local
   pointer (glibc's tsearch: trecurse calls its parameter action, another
   unit has a type action: csema wrote the call of action, ttpc "unknown
   function: action" for every program reaching misc.ff), and a local of a
   struct set from a conditional, declared and then assigned.  */
#include <stdio.h>
typedef int action;
static int twice (int x) { return 2 * x; }
static int run (int (*action) (int), int v) { return action (v) + 1; }
struct big { int a[8]; };
static int agg (int n)
{
  struct big action = { { n, 1, 2, 3, 4, 5, 6, n + 7 } };
  return action.a[0] + action.a[7];
}
static int agg2 (int n)
{
  struct big one = { { 1 } }, two = { { 2 } };
  struct big action = n > 0 ? one : two;
  return action.a[0];
}
static action four (void) { action a = 4; return a; }
int main (void)
{
  int (*action) (int) = twice;
  printf ("%d %d %d %d %d %d\n", run (twice, 20), agg (3), action (5), agg2 (1), agg2 (-1), four ());
  return 0;
}
