/* Copyright (C) 2026 Nico Verrijdt
   This file is part of ttp. It is free software: you can redistribute it
   and/or modify it under the terms of the GNU General Public License as
   published by the Free Software Foundation, version 3 of the License.
   It comes with no warranty. See the file LICENSE for the full text.  */
/* ovfmix.c: __builtin_add_overflow of an unsigned int and an int into an unsigned int (GnuTLS's
   gnutls_x509_trust_list_verify_crt2) and __builtin_mul_overflow of an unsigned int by an int into a u64
   (GnuTLS's str_escape), and of a u64 by an unsigned int into a u64 (GnuTLS's
   gnutls_x509_name_constraints_check_crt); gcc prints
   0 7 1 1 1 4294967295 0 12884901885 1 1 1 2 0 4294967295000 */
#include <stdio.h>
#include <stdint.h>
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
  (void) ib;
  printf ("%d %u %d %u %d %u %d %llu %d %d\n", o1, r1, o2, r2, o3, r3, o4, (unsigned long long) m1, o5, (int) (m2 == (uint64_t) -10));
  printf ("%d %llu %d %llu\n", o6, (unsigned long long) m3, o7, (unsigned long long) m4);
  return 0;
}
