/* A vector local set in its declaration from an always_inline wrapper's
   call, which csema writes as a : of the wrapper's value (xz's dict_repeat
   on x86_64, LZMA_LZ_DECODER_CONFIG 2: const __m128i x0 = _mm_loadu_si128
   (p); ttpc took the lone : as x0's items and stored the address's bytes:
   every xz stream with a match "Compressed data is corrupt"): csema
   assigns it after the declaration. Elsewhere than x86_64 the same copy
   byte by byte, the same output.
   Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
   software under the GNU General Public License, version 3; no warranty.  */
#include <stdio.h>
#include <string.h>
#ifdef __x86_64__
#include <emmintrin.h>
#endif
static unsigned char buf[96];
static __attribute__ ((noinline)) void cp (size_t pos, size_t back, size_t left)
{
  size_t end = pos + left;
  do {
#ifdef __x86_64__
    const __m128i x0 = _mm_loadu_si128 ((__m128i *) (buf + back));
    const __m128i x1 = _mm_loadu_si128 ((__m128i *) (buf + back + 16));
    _mm_storeu_si128 ((__m128i *) (buf + pos), x0);
    _mm_storeu_si128 ((__m128i *) (buf + pos + 16), x1);
#else
    int i;
    for (i = 0; i < 32; i++) buf[pos + i] = buf[back + i];
#endif
    back += 32;
    pos += 32;
  } while (pos < end);
}
int main (void)
{
  int i;
  memcpy (buf, "abcdefghijklmnopqrstuvwxyz0123456789", 36);
  cp (40, 1, 20);
  for (i = 40; i < 72; i++) putchar (buf[i] ? buf[i] : '.');
  putchar ('\n');
  return 0;
}
