/* Copyright (C) 2026 Nico Verrijdt
   This file is part of ttp. It is free software: you can redistribute it
   and/or modify it under the terms of the GNU General Public License as
   published by the Free Software Foundation, version 3 of the License.
   It comes with no warranty. See the file LICENSE for the full text.  */
/* simdpcl.c: SIMD step 1, x86_64's 128-bit intrinsics of xz's, gnulib's and coreutils' pclmul CRCs (pclmul,
   SSSE3, SSE4.1: builtins-x86_64.ff.txt's asm functions, csema's immediates of _mm_clmulepi64_si128 and kin)
   each once, and __builtin_cpu_supports (libgcc's cpuinfo); gcc's prints the same. Another target prints
   only its line. */
#ifdef __x86_64__
#include <immintrin.h>
#endif
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#ifdef __x86_64__
static void show (const char *n, __m128i v) { uint64_t q[2]; memcpy (q, &v, 16); printf ("%s %016llx %016llx\n", n, (unsigned long long) q[1], (unsigned long long) q[0]); }
__attribute__ ((target ("ssse3,sse4.1,pclmul")))
static void run (const unsigned char *buf)
{
  __m128i a = _mm_loadu_si128 ((const __m128i *) buf);
  __m128i b = _mm_loadu_si128 ((const __m128i *) (buf + 16));
  __m128i k = _mm_set_epi64x (0x1234567887654321LL, (long long) 0xfedcba9889abcdefULL);
  show ("xor", _mm_xor_si128 (a, b));
  show ("and", _mm_and_si128 (a, k));
  show ("or", _mm_or_si128 (a, k));
  show ("clmul00", _mm_clmulepi64_si128 (a, k, 0x00));
  show ("clmul01", _mm_clmulepi64_si128 (a, k, 0x01));
  show ("clmul10", _mm_clmulepi64_si128 (a, k, 0x10));
  show ("clmul11", _mm_clmulepi64_si128 (a, k, 0x11));
  show ("shuf", _mm_shuffle_epi8 (a, b));
  show ("srli8", _mm_srli_si128 (a, 8));
  show ("srli4", _mm_srli_si128 (a, 4));
  show ("slli8", _mm_slli_si128 (a, 8));
  printf ("ext32 %x %x\n", (unsigned) _mm_extract_epi32 (a, 0), (unsigned) _mm_extract_epi32 (a, 3));
  printf ("ext64 %llx\n", (unsigned long long) _mm_extract_epi64 (a, 1));
  show ("ins32", _mm_insert_epi32 (a, 0x55aa55aa, 2));
  show ("ins64", _mm_insert_epi64 (a, 0x1122334455667788LL, 1));
  show ("cvt", _mm_cvtsi64_si128 (0x0102030405060708LL));
  printf ("cvt32 %x\n", (unsigned) _mm_cvtsi128_si32 (b));
  show ("blend", _mm_blendv_epi8 (a, b, k));
  show ("zero", _mm_setzero_si128 ());
  show ("set32", _mm_set_epi32 (1, 2, 3, 4));
  show ("set8", _mm_set_epi8 (15, 14, 13, 12, 11, 10, 9, 8, 7, 6, 5, 4, 3, 2, 1, 0));
  __m128i out;
  _mm_storeu_si128 (&out, _mm_xor_si128 (a, k));
  show ("store", out);
}
#endif
int main (void)
{
#ifdef __x86_64__
  unsigned char buf[32];
  for (int i = 0; i < 32; i++) buf[i] = (unsigned char) (i * 37 + 11);
  printf ("pclmul %d sse4.1 %d\n", __builtin_cpu_supports ("pclmul") != 0, __builtin_cpu_supports ("sse4.1") != 0);
  if (__builtin_cpu_supports ("pclmul") && __builtin_cpu_supports ("sse4.1"))
    run (buf);
#else
  printf ("not x86_64\n");
#endif
  return 0;
}
