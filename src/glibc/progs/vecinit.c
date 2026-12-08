/* Copyright (C) 2026 Nico Verrijdt
   This file is part of ttp. It is free software: you can redistribute it
   and/or modify it under the terms of the GNU General Public License as
   published by the Free Software Foundation, version 3 of the License.
   It comes with no warranty. See the file LICENSE for the full text.  */
/* vecinit.c: an array of vectors initialized by brace elision (gzip's __m128i in256[4] = {0}): the items fill the
   lanes of one vector after the other; gcc prints 0 0 3 0 2 0 7 3 0 */
#include <stdio.h>
typedef long long v2 __attribute__ ((vector_size (16)));
static v2 g[3] = { 0 };
static v2 h[2] = { 5, 7, 3 };
int main (void)
{
  v2 a[4] = { 0 };
  v2 b = { 0 };
  v2 c[2] = { { 1, 2 }, { 3, 4 } };
  v2 d[2] = { 5, 7, 3 };
  printf ("%lld %lld %lld %lld %lld %lld %lld %lld %lld\n", a[3][1], b[1], c[1][0], g[2][1], c[0][1], d[1][1], d[0][1] + h[0][1] - 7, d[1][0], h[1][1]);
  return 0;
}
