/* Copyright (C) 2026 Nico Verrijdt
   This file is part of ttp. It is free software: you can redistribute it
   and/or modify it under the terms of the GNU General Public License as
   published by the Free Software Foundation, version 3 of the License.
   It comes with no warranty. See the file LICENSE for the full text.  */

/* What csema did otherwise than gcc in tests4's round 14: __PRETTY_FUNCTION__
   in C, gcc's the function's name where clang's is its prototype (nptl's
   tst-stack4, assert's message); a tag that a typedef of an anonymous struct
   names too, of other fields: two names in C, both struct stack_t in csema,
   the typedef's three fields taken for the tag's four (nptl's tst-guard1's
   struct stack_t beside signal.h's typedef struct { ... } stack_t).  */
#include <signal.h>
#include <stdio.h>

struct stack_t
{
  char *stack;
  size_t stacksize;
  char *guard;
  size_t guardsize;
};

static struct stack_t
info (char *p)
{
  return (struct stack_t) { p, 4096, p + 8, 16 };
}

static const char *
pretty (int x)
{
  return x ? __PRETTY_FUNCTION__ : "";
}

int
main (void)
{
  char buf[32];
  stack_t ss = { 0 };
  struct stack_t s = info (buf);
  ss.ss_size = 3 * (sizeof s / sizeof (size_t));
  printf ("%s %zu %zu %d %zu\n", pretty (1), s.stacksize, s.guardsize,
	  (int) (s.guard - s.stack), ss.ss_size);
  return 0;
}
