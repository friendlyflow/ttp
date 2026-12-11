/* Copyright (C) 2026 Nico Verrijdt
   This file is part of ttp. It is free software: you can redistribute it
   and/or modify it under the terms of the GNU General Public License as
   published by the Free Software Foundation, version 3 of the License.
   It comes with no warranty. See the file LICENSE for the full text.  */

/* aarch64's inline asm through the shared translator's text reader (s2ff's asmx.c, asmx_a64_line): a local
   label, add and cmp of registers and immediates, b.ne and bne, cbz to a label (SME's load_za in misc's
   tst-sme-*); elsewhere the same in C, so that the output is one on every target.  */
#include <stdio.h>

static __attribute__ ((noinline)) unsigned long
count_to (unsigned long n)
{
  unsigned long i = 0, sum = 0;
#ifdef __aarch64__
  register unsigned long x15 asm ("x15") = 0;
  register unsigned long x16 asm ("x16") = 0;
  register unsigned long x17 asm ("x17") = n;
  asm volatile (
    "cbz     x17, .L_done\n"
    ".L_loop:\n"
    "add     x15, x15, 1\n"
    "add     x16, x16, x15\n"
    "cmp     x15, x17\n"
    "bne     .L_loop\n"
    ".L_done:\n"
    : "+r" (x15), "+r" (x16), "+r" (x17));
  i = x15;
  sum = x16;
#else
  while (i < n) { i++; sum += i; }
#endif
  return i * 1000 + sum;
}

static __attribute__ ((noinline)) unsigned int
wloop (unsigned int n)
{
  unsigned int r = 0;
#ifdef __aarch64__
  asm volatile (
    "1:\n"
    "add     %w0, %w0, 3\n"
    "subs    %w1, %w1, #1\n"
    "b.ne    1b\n"
    : "+r" (r), "+r" (n));
#else
  while (n--) r += 3;
#endif
  return r;
}

int
main (void)
{
  printf ("count_to %lu %lu, wloop %u\n", count_to (10), count_to (0), wloop (7));
  return 0;
}
