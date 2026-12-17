/* Copyright (C) 2026 Nico Verrijdt
   This file is part of ttp. It is free software: you can redistribute it
   and/or modify it under the terms of the GNU General Public License as
   published by the Free Software Foundation, version 3 of the License.
   It comes with no warranty. See the file LICENSE for the full text.  */
/* ovfmix.c: __builtin_add_overflow of an unsigned int and an int into an unsigned int (GnuTLS's
   gnutls_x509_trust_list_verify_crt2) and __builtin_mul_overflow of an unsigned int by an int into a u64
   (GnuTLS's str_escape), and of a u64 by an unsigned int into a u64 (GnuTLS's
   gnutls_x509_name_constraints_check_crt); __builtin_add_overflow of a size_t and an int into an int (bash's
   printf_builtin: u64 int int, arm's u32 int int) and of an intmax_t and an int into a size_t (bash's mkseq:
   long int u64, arm's i64 int u32); gcc prints
   0 7 1 1 1 4294967295 0 12884901885 1 1 1 2 0 4294967295000
   0 5 1 -7 1 -2147483648 0 -100 1 0 0 7 0 0 1 1 */
#include <stdio.h>
#include <stdint.h>
/* (no <stddef.h>: gcc 16 preprocesses as C23, whose stddef.h has nullptr_t, which sends csemacheck's
   clang to gnu23, where the builtins read as (...); size_t comes from stdio.h) */
static volatile unsigned int ua = 10, ub = 4294967295u, uc = 0;
static volatile int ia = -3, ib = 0, ic = 2, id = -1, ie = 3;
int main (void)
{
  unsigned int r1, r2, r3;
  uint64_t m1, m2, m3, m4;
  static volatile uint64_t wa = 6148914691236517206u, wb = 1000;
  int o1 = __builtin_add_overflow (ua, ia, &r1);
  int o2 = __builtin_add_overflow (ub, ic, &r2);
  int o3 = __builtin_add_overflow (uc, id, &r3);
  int o4 = __builtin_mul_overflow (ub, ie, &m1);
  int o5 = __builtin_mul_overflow (ua, id, &m2);
  int o6 = __builtin_mul_overflow (wa, (unsigned int) ie, &m3);
  int o7 = __builtin_mul_overflow (wb, ub, &m4);
  static volatile size_t za = 5, zb = (size_t) 4294967295u + 4, zc = 2147483647, zd = 100;
  static volatile intmax_t ja = -5, jb = 10, jc = -1, jd = (intmax_t) 1 << 40;
  int p1, p2, p3, p4;
  size_t q1, q2, q3, q4;
  int o8 = __builtin_add_overflow (za, ib, &p1);
  int o9 = __builtin_add_overflow (zb, -10, &p2);
  int o10 = __builtin_add_overflow (zc, 1, &p3);
  int o11 = __builtin_add_overflow (zd, -200, &p4);
  int o12 = __builtin_add_overflow (ja, ic, &q1);
  int o13 = __builtin_add_overflow (jb, -3, &q2);
  int o14 = __builtin_add_overflow (jc, 1, &q3);
  int o15 = __builtin_add_overflow (jd, -5, &q4);
  (void) ib;
  printf ("%d %u %d %u %d %u %d %llu %d %d\n", o1, r1, o2, r2, o3, r3, o4, (unsigned long long) m1, o5, (int) (m2 == (uint64_t) -10));
  printf ("%d %llu %d %llu\n", o6, (unsigned long long) m3, o7, (unsigned long long) m4);
  printf ("%d %d %d %d %d %d %d %d ", o8, p1, (int) (o9 == (sizeof (size_t) == 8)), sizeof (size_t) == 8 ? p2 : -7, o10, p3, o11, p4);
  printf ("%d %llu %d %llu %d %llu %d %d\n", o12, (unsigned long long) (q1 + 3), o13, (unsigned long long) q2, o14, (unsigned long long) q3,
          (int) (o15 == (sizeof (size_t) == 4)), (int) (q4 == (size_t) (((intmax_t) 1 << 40) - 5)));
  return 0;
}
