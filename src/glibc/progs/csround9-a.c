/* Copyright (C) 2026 Nico Verrijdt
   This file is part of ttp. It is free software: you can redistribute it
   and/or modify it under the terms of the GNU General Public License as
   published by the Free Software Foundation, version 3 of the License.
   It comes with no warranty. See the file LICENSE for the full text.  */

/* What csema got wrong on arm in tests4's round 8, a program of three units
   (b and c archive members, as support's): a function one unit declares
   under an asm label, twin as twin64 (support/timespec.h's timespec_sub as
   timespec_sub_time64 in the -time64 units), and another unit defines
   plainly (timespec-sub.c's timespec_sub): the label is that unit's
   declaration's only (misc's tst-adjtimex ...: unknown function
   timespec_sub); and a program's anonymous member named as a record of its
   tree, __mbstate_t __value, of other fields: its own (io's tst-fts on
   arm: fts.h's FTS fts_cycle was the tree's, chdir_counter unknown).  */
#include <stdio.h>

int twin (int x);
int call_twin64 (int x);
int mb_value (void);

int
main (void)
{
  printf ("twin %d, twin64 %d, mbstate %d\n", twin (1), call_twin64 (1), mb_value ());
  return 0;
}
