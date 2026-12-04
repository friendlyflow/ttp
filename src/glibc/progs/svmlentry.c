/* Copyright (C) 2026 Nico Verrijdt
   This file is part of ttp. It is free software: you can redistribute it
   and/or modify it under the terms of the GNU General Public License as
   published by the Free Software Foundation, version 3 of the License.
   It comes with no warranty. See the file LICENSE for the full text.  */

/* asm that reads a data label s2ff writes as an entry of another asm
   function, its words in a layer (fault 50, tests4's svmlsse4.c: libmvec's
   _ZGVbN4v_tanhf_sse4 reads __svml_stanh_data_internal_avx2, a label of
   _ZGVdN8v_tanhf_avx2): ttpc stopped "unknown name" where both were
   reached. x86_64's alone; another target prints 1.  */
#include <stdio.h>
#ifdef __x86_64__
extern char __svml_stanh_data_internal_avx2, _ZGVbN4v_tanhf_sse4;
char *volatile p;
#endif
int main (void)
{
#ifdef __x86_64__
  p = &_ZGVbN4v_tanhf_sse4;
  p = &__svml_stanh_data_internal_avx2;
  printf ("%d\n", p != 0);
#else
  printf ("1\n");
#endif
  return 0;
}
