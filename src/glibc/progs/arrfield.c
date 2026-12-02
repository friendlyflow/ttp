/* Copyright (C) 2026 Nico Verrijdt
   This file is part of ttp. It is free software: you can redistribute it
   and/or modify it under the terms of the GNU General Public License as
   published by the Free Software Foundation, version 3 of the License.
   It comes with no warranty. See the file LICENSE for the full text.  */

/* Both readings of a leaf after an array in a path (fault 41): s->pts->x
   and s->opts->pos_prev (-> on an array: the first element's field) with
   locals x and pos_prev in scope, and s->pts[x].y and s->opts[pos_prev]
   (an index named as a field of the element; opts' element a typedef's
   anonymous struct, liblzma's lzma_optimal). csema writes the first
   arr / 0 / f and the index in a :, so neither can be read as the other.
   gcc's prints "35 8". */
#include <stdio.h>
typedef struct { int state; unsigned pos_prev; } optimal;
struct pt { long x, y; };
struct S { struct pt pts[4]; optimal opts[4]; };
static long first (struct S *s) { long x = 2; unsigned pos_prev = 3; return s->pts->x + x + s->opts->pos_prev + pos_prev; }
static long idx (struct S *s) { long x = 2; unsigned pos_prev = 3; return s->pts[x].y + s->opts[pos_prev].state; }
int main (void)
{
  static struct S s;
  s.pts[0].x = 10; s.pts[2].x = 99; s.pts[2].y = 7; s.opts[0].pos_prev = 20; s.opts[3].pos_prev = 50; s.opts[3].state = 1;
  printf ("%ld %ld\n", first (&s), idx (&s));
  return 0;
}
