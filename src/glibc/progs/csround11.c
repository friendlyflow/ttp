/* Copyright (C) 2026 Nico Verrijdt
   This file is part of ttp. It is free software: you can redistribute it
   and/or modify it under the terms of the GNU General Public License as
   published by the Free Software Foundation, version 3 of the License.
   It comes with no warranty. See the file LICENSE for the full text.  */

/* C23's bit functions of unsigned __int128 (stdbit128.ff.txt, mkstdbit.pl
   --u128; stdlib's tst-stdbit-builtins: csema had only 8 to 64 bits), where
   ttpc has the type: riscv64, x86_64, aarch64; arm has none (as gcc).  */
#include <stdio.h>

int
main (void)
{
#ifdef __SIZEOF_INT128__
  volatile unsigned __int128 a = ((unsigned __int128) 1 << 100) | 6, z = 0, m = ~(unsigned __int128) 0;
  volatile unsigned __int128 lo = 0xf0;
  unsigned __int128 r = __builtin_stdc_rotate_left (a, 30);
  printf ("lz %u %u %u, lo %u, tz %u %u, to %u\n", __builtin_stdc_leading_zeros (a), __builtin_stdc_leading_zeros (z),
          __builtin_stdc_leading_zeros (lo), __builtin_stdc_leading_ones (m), __builtin_stdc_trailing_zeros (a),
          __builtin_stdc_trailing_zeros (z), __builtin_stdc_trailing_ones (lo));
  printf ("flo %u flz %u fto %u ftz %u\n", __builtin_stdc_first_leading_one (a), __builtin_stdc_first_leading_zero (a),
          __builtin_stdc_first_trailing_one (a), __builtin_stdc_first_trailing_zero (a));
  printf ("co %u cz %u single %d %d width %u\n", __builtin_stdc_count_ones (a), __builtin_stdc_count_zeros (a),
          (int) __builtin_stdc_has_single_bit (a), (int) __builtin_stdc_has_single_bit (lo + 16), __builtin_stdc_bit_width (a));
  printf ("floor %d ceil %d %d\n", __builtin_stdc_bit_floor (a) == (unsigned __int128) 1 << 100,
          __builtin_stdc_bit_ceil (a) == (unsigned __int128) 1 << 101, __builtin_stdc_bit_ceil (m) == 0);
  printf ("rotl %llx %llx, rotr %d\n", (unsigned long long) (r >> 64), (unsigned long long) r,
          __builtin_stdc_rotate_right (r, 30) == a);
#else
  puts ("no unsigned __int128 on this target");
#endif
  return 0;
}
