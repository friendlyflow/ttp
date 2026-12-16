/* Copyright (C) 2026 Nico Verrijdt
   This file is part of ttp. It is free software: you can redistribute it
   and/or modify it under the terms of the GNU General Public License as
   published by the Free Software Foundation, version 3 of the License.
   It comes with no warranty. See the file LICENSE for the full text.  */
/* c23attr.c: C23's attributes after a declarator's name, before its [] or () too (GnuTLS's crau.h:
   struct crau_context_stack_st *stack [[__maybe_unused__]]), and at a declaration's and a statement's start;
   gcc prints 7 12 3 6 */
#include <stdio.h>
struct st { int depth; };
static int push (struct st *stack [[__maybe_unused__]], long context [[maybe_unused]]) { return 7; }
static int table [[maybe_unused]] [3] = { 4, 5, 3 };
static int twice [[__maybe_unused__]] (int x) { return 2 * x; }
[[nodiscard]] static int pick (int k)
{
  int r = 0;
  switch (k) {
  case 1:
    r += 1;
    [[fallthrough]];
  case 2:
    r += 11;
    break;
  default:
    r = -1;
  }
  return r;
}
int main (void)
{
  struct st s [[maybe_unused]] = { 1 };
  int v [[maybe_unused]] = pick (1);
  printf ("%d %d %d %d\n", push (&s, 2), v, table[2], twice (3));
  return 0;
}
