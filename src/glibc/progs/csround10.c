/* Copyright (C) 2026 Nico Verrijdt
   This file is part of ttp. It is free software: you can redistribute it
   and/or modify it under the terms of the GNU General Public License as
   published by the Free Software Foundation, version 3 of the License.
   It comes with no warranty. See the file LICENSE for the full text.  */

/* What csema did not take in tests4's round 8: the count of a
   variable-length array reading an array's element, char buffer
   [line_lengths[lineno] + 2] (malloc's tst-interpose run_tests); an asm
   line with a C comment, .inst 0x9ac10000 /* subp x0, x0, x1 *\/ (support's
   MTE address_diff on aarch64: tst-memalign-2, tst-realloc ...), the
   comment taken for operands.  */
#include <stdio.h>

static int g[] = { 4, 9 };

static long
inst_nop (long x)
{
#ifdef __aarch64__
  asm volatile (".inst 0xd503201f /* nop */\n" "nop /* a comment alone */" ::: "memory");
#endif
  return x + 1;
}

int
main (void)
{
  static const int lens[] = { 0, 45, 3, -1 };
  for (int i = 0; lens[i] >= 0; ++i)
    {
      char buf[lens[i] + 2];
      int m[g[i % 2] * 2];
      printf ("vla %d %d\n", (int) sizeof buf, (int) sizeof m);
    }
  printf ("inst %ld\n", inst_nop (41));
  return 0;
}
