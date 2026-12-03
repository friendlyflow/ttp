/* Copyright (C) 2026 Nico Verrijdt
   This file is part of ttp. It is free software: you can redistribute it
   and/or modify it under the terms of the GNU General Public License as
   published by the Free Software Foundation, version 3 of the License.
   It comes with no warranty. See the file LICENSE for the full text.  */

/* x86_64 GNU asm as xz's range decoder writes it: named operands
   (%[name]), "n" constants, the modifiers %b %w %k %q (a register's 8,
   16, 32, 64 bits) and %c (a constant without $), a numeric label
   repeated (1: and jae 1f, twice), and instructions csema's own list has
   none of (cmp, jae, shl, shr, inc, lea, imul, cmov, sbb, movzwl, a mov
   to and from memory, indexed): csema takes their words from s2ff's
   translation (tools/dev/s2ff/asmx.c), the shortest form of each. The
   other targets compute the same in C. gcc's prints "12340000 991231 2"
   and then the bits' line. */
#include <stdio.h>
#include <stdint.h>

typedef uint32_t u32;
typedef uint16_t u16;

/* two normalize steps: below 1 << 24, both shifted and a byte read in; then code - 3 */
static void norm (u32 *range, u32 *code, const unsigned char **in)
{
  u32 r = *range, c = *code;
  const unsigned char *p = *in;
#if defined __x86_64__
  __asm__ ("cmp %[top], %[range]\n\t"
           "jae 1f\n\t"
           "shl %[sh], %[code]\n\t"
           "mov (%[p]), %b[code]\n\t"
           "shl %[sh], %[range]\n\t"
           "inc %[p]\n"
           "1:\n\t"
           "cmp %[top], %[range]\n\t"
           "jae 1f\n\t"
           "shl %[sh], %[code]\n\t"
           "mov (%[p]), %b[code]\n\t"
           "shl %[sh], %[range]\n\t"
           "inc %[p]\n"
           "1:\n\t"
           "lea %c[off](%q[code]), %[code]\n"
           : [range] "+&r" (r), [code] "+&r" (c), [p] "+&r" (p)
           : [top] "n" (1u << 24), [sh] "n" (8), [off] "n" (-3)
           : "cc", "memory");
#else
  int k;
  for (k = 0; k < 2; k++)
    if (r < (1u << 24)) { c = (c << 8) | *p; r <<= 8; p++; }
  c = c - 3;
#endif
  *range = r;
  *code = c;
  *in = p;
}

/* one bit as xz decodes it: bound = (range >> 11) * prob; the bit is code >= bound
   (code, range and prob updated as rc_update_0/1, branchless: cmov, sbb) */
static u32 bit (u32 *range, u32 *code, u16 *probs, unsigned long i)
{
  u32 r = *range, c = *code, t0, t1, b = 0, pr;
#if defined __x86_64__
  __asm__ ("movzwl (%[pb], %q[i], 2), %[pr]\n\t"
           "mov %[range], %[t0]\n\t"
           "shr %[tb], %[range]\n\t"
           "imul %[pr], %[range]\n\t"
           "sub %[range], %[t0]\n\t"
           "mov %[code], %[t1]\n\t"
           "sub %[range], %[code]\n\t"
           "cmovae %[t0], %[range]\n\t"
           "cmovb %[t1], %[code]\n\t"
           "lea %c[ofs](%q[pr]), %[t0]\n\t"
           "cmovae %[pr], %[t0]\n\t"
           "sbb $-1, %[b]\n\t"
           "shr %[mv], %[t0]\n\t"
           "sub %[t0], %[pr]\n\t"
           "mov %w[pr], (%[pb], %q[i], 2)\n\t"
           "mov %k[b], %k[b]\n"
           : [range] "+&r" (r), [code] "+&r" (c), [t0] "=&r" (t0), [t1] "=&r" (t1), [b] "+&r" (b), [pr] "=&r" (pr)
           : [pb] "r" (probs), [i] "r" (i), [tb] "n" (11), [mv] "n" (5), [ofs] "n" ((1 << 5) - 1 - 2048)
           : "cc", "memory");
#else
  u32 bound;
  pr = probs[i];
  bound = (r >> 11) * pr;
  if (c < bound) { r = bound; pr += (2048 - pr) >> 5; b = 0; }
  else { r -= bound; c -= bound; pr -= pr >> 5; b = 1; }
  probs[i] = (u16) pr;
  (void) t0; (void) t1;
#endif
  *range = r;
  *code = c;
  return b;
}

int main (void)
{
  static const unsigned char buf[] = { 0x12, 0x34, 0x56 };
  const unsigned char *p = buf;
  u32 r = 0x1234, c = 0x99, r2 = 0xffffffffu, c2 = 0x40000000u, r3 = 0xffffffffu, c3 = 0xf0000000u, b1, b2, b3;
  u16 probs[4] = { 1024, 1024, 2000, 77 };
  norm (&r, &c, &p);
  b1 = bit (&r2, &c2, probs, 1);
  b2 = bit (&r2, &c2, probs, 1);
  b3 = bit (&r3, &c3, probs, 3);
  printf ("%x %x %d\n%u %u %u %x %x %u %u %u %x %x\n", r, c, (int) (p - buf), b1, b2, b3, r2, c2, probs[1], probs[2], probs[3], r3, c3);
  return 0;
}
