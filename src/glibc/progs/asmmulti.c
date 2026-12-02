/* Copyright (C) 2026 Nico Verrijdt
   This file is part of ttp. It is free software: you can redistribute it
   and/or modify it under the terms of the GNU General Public License as
   published by the Free Software Foundation, version 3 of the License.
   It comes with no warranty. See the file LICENSE for the full text.  */

/* GNU asm statements of two and three register outputs ("+&r", "=&r")
   and clobbers, as xz's range decoder has them: csema writes each as an
   asm function of the operands' addresses and inputs, which loads the
   "+" ones, runs the template and stores every output (before, it
   stopped: "an asm statement with two register outputs"). x86_64: a
   128-bit and a 192-bit add (addq, adcq), a 32-bit pair (addl, adcl), an
   "=&r" output beside a "+&r" one; aarch64: two outputs swapped, three
   rotated through an "=&r" temporary, a clobbered register; the other
   targets compute the same in C. gcc's prints
   "1 1 0 2 1 5 6 30 4 99 7 5 9 3". */
#include <stdio.h>

typedef unsigned long u64;
typedef unsigned int u32;

static void add128 (u64 *lo, u64 *hi, u64 blo, u64 bhi)
{
  u64 l = *lo, h = *hi;
#if defined __x86_64__
  __asm__ ("addq %2, %0\n\tadcq %3, %1" : "+&r" (l), "+&r" (h) : "r" (blo), "r" (bhi) : "cc");
#else
  u64 s = l + blo;
  h = h + bhi + (s < l);
  l = s;
#endif
  *lo = l;
  *hi = h;
}

static void add192 (u64 *a, u64 *b, u64 *c, u64 x, u64 y, u64 z)
{
  u64 p = *a, q = *b, r = *c;
#if defined __x86_64__
  __asm__ ("addq %3, %0\n\tadcq %4, %1\n\tadcq %5, %2" : "+&r" (p), "+&r" (q), "+&r" (r) : "r" (x), "r" (y), "r" (z) : "cc", "rcx");
#else
  u64 s = p + x, c1 = s < p, t = q + y, c2 = t < q, t2 = t + c1;
  c2 = c2 | (t2 < t);
  r = r + z + c2;
  q = t2;
  p = s;
#endif
  *a = p;
  *b = q;
  *c = r;
}

static void add64of32 (u32 *lo, u32 *hi, u32 blo, u32 bhi)
{
  u32 l = *lo, h = *hi;
#if defined __x86_64__
  __asm__ ("addl %2, %0\n\tadcl %3, %1" : "+&r" (l), "+&r" (h) : "r" (blo), "r" (bhi) : "cc");
#else
  u32 s = l + blo;
  h = h + bhi + (s < l);
  l = s;
#endif
  *lo = l;
  *hi = h;
}

/* t = a, u += b */
static void copyadd (u64 *t, u64 *u, u64 a, u64 b)
{
  u64 tt, uu = *u;
#if defined __x86_64__
  __asm__ ("xorq %0, %0\n\taddq %2, %0\n\taddq %3, %1" : "=&r" (tt), "+&r" (uu) : "r" (a), "r" (b) : "cc");
#else
  tt = a;
  uu = uu + b;
#endif
  *t = tt;
  *u = uu;
}

/* x = b, y = a */
static void swap2 (u64 *x, u64 *y, u64 a, u64 b)
{
  u64 xx, yy;
#if defined __aarch64__
  __asm__ ("mov %0, %3\n\tmov %1, %2" : "=&r" (xx), "=&r" (yy) : "r" (a), "r" (b) : "cc", "x9");
#else
  xx = b;
  yy = a;
#endif
  *x = xx;
  *y = yy;
}

/* (a, b, c) = (b, c, a) */
static void rot3 (u64 *a, u64 *b, u64 *c)
{
  u64 p = *a, q = *b, r = *c, t;
#if defined __aarch64__
  __asm__ ("mov %3, %0\n\tmov %0, %1\n\tmov %1, %2\n\tmov %2, %3" : "+&r" (p), "+&r" (q), "+&r" (r), "=&r" (t));
#else
  t = p;
  p = q;
  q = r;
  r = t;
#endif
  (void) t;
  *a = p;
  *b = q;
  *c = r;
}

int main (void)
{
  u64 lo = ~0UL, hi = 0, a = ~0UL, b = ~0UL, c = 1, t, u = 20, x, y, p = 3, q = 5, r = 9;
  u32 l32 = 0xffffffffu, h32 = 1;
  add128 (&lo, &hi, 2, 0);
  add192 (&a, &b, &c, 1, 0, 0);
  add64of32 (&l32, &h32, 6, 4);
  copyadd (&t, &u, 30, 10);
  swap2 (&x, &y, 99, 4);
  rot3 (&p, &q, &r);
  printf ("%lu %lu %lu %lu %lu %u %u %lu %lu %lu %lu %lu %lu %lu\n", lo, hi, a + b, c, (u64) 1, l32, h32, t, x, y, u - 23, p, q, r);
  return 0;
}
