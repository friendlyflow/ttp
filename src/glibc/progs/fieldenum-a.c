/* Two units' enums of one constant's name and other values, one an
   anonymous enum of a struct's field, the other a tagged enum declared in a
   struct's field (xz's lzma_decoder.c, SEQ_COPY 22, and lzma2_decoder.c's
   enum sequence { ..., SEQ_COPY }, 7: lzma_decode stored 7, each resume in
   a match corrupt): csema indexes the tagged one as one at the top, its
   constants named with its unit.
   Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
   software under the GNU General Public License, version 3; no warranty.  */
#include <stdio.h>
typedef struct { enum { SEQ_NORMALIZE, SEQ_IS_MATCH, SEQ_LITERAL, SEQ_EOPM, SEQ_COPY } sequence; int len; } dec1;
int b_run (int);
static __attribute__((noinline)) void a_set (dec1 *c) { c->sequence = SEQ_COPY; }
int main (void)
{
  dec1 c = { SEQ_NORMALIZE, 0 };
  a_set (&c);
  printf ("%d %d\n", (int) c.sequence, b_run (0));
  return 0;
}
