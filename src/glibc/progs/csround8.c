/* Copyright (C) 2026 Nico Verrijdt
   This file is part of ttp. It is free software: you can redistribute it
   and/or modify it under the terms of the GNU General Public License as
   published by the Free Software Foundation, version 3 of the License.
   It comes with no warranty. See the file LICENSE for the full text.  */

/* What csema got wrong in tests4's round 8 (misc, io, dirent, malloc):
   the address of a compound literal of a scalar, &(int){0x20} (tst-syslog:
   ttpc: unknown name: 32); a second designator into the same member of a
   union that is not its first (tst-pidfd's ._sifields._kill.si_uid, lost);
   __alignof__ of a typedef aligned (2) of char (tst-alloc_buffer: 1);
   __builtin_mul_overflow u32 int u32 and __builtin_add_overflow u32 int u64
   (tst-fd_to_filename, tst-getdents64: not in builtins.ff.txt). */
#include <stdio.h>

struct in { int a, b; };
struct out { int x; union { long l; struct in k; } u; int y; };
typedef char __attribute__ ((aligned (2))) char2;

static int
sum (int *p, long *q, short *s)
{
  return *p + (int) *q + *s;
}

int
main (void)
{
  struct out o = { .x = 1, .u.k.a = 5, .u.k.b = 6, .y = 4 };
  volatile unsigned int u = 3000000000u;
  volatile int i = 2, m = -5;
  unsigned int r32;
  unsigned long rw;
  int ov1, ov2, ov3;
  printf ("literals %d\n", sum (&(int){0x20}, &(long){30}, &(short){3}));
  printf ("union %d %d %d %d\n", o.x, o.u.k.a, o.u.k.b, o.y);
  printf ("alignof char2 %d, sizeof %d\n", (int) __alignof__ (char2), (int) sizeof (char2));
  ov1 = __builtin_mul_overflow (u, i, &r32);
  ov2 = __builtin_add_overflow (u, m, &rw);
  ov3 = __builtin_add_overflow (2u, m, &rw);
  printf ("overflow %d %u, %d, %d %d\n", ov1, r32, ov2, ov3, rw + 3 == 0);
  return 0;
}
