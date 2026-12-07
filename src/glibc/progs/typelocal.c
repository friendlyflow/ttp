/* Copyright (C) 2026 Nico Verrijdt
   This file is part of ttp. It is free software: you can redistribute it
   and/or modify it under the terms of the GNU General Public License as
   published by the Free Software Foundation, version 3 of the License.
   It comes with no warranty. See the file LICENSE for the full text.  */

/* Locals and a parameter named as the types they are (gnulib's fdutimens:
   struct timeval timeval[2]; struct timeval *t; and a parameter struct
   timespec const timespec[2]): a declaration of that type after them stays
   one. csema writes a local named as a type it spells bare (glibc's
   timeval, the tree's) with a ', timeval', since ttpc takes t: timeval *
   pointer after a local timeval for a label (localabel.pl): gzip's
   "unknown name: t".  */
#include <stdio.h>
#include <sys/time.h>
#include <time.h>
static long f (struct timespec const timespec[2])
{
  struct timeval timeval[2];
  struct timeval *t;
  if (timespec)
    {
      timeval[0] = (struct timeval) { timespec[0].tv_sec, timespec[0].tv_nsec / 1000 };
      timeval[1] = (struct timeval) { timespec[1].tv_sec, timespec[1].tv_nsec / 1000 };
      t = timeval;
    }
  else
    t = 0;
  return t ? t[0].tv_sec + t[1].tv_usec : -1;
}
static int g (void)
{
  struct tm tm;
  struct tm *p = &tm;
  tm.tm_year = 3;
  return p->tm_year + (int) sizeof tm / (int) sizeof (struct tm);
}
int main (void)
{
  struct timespec ts[2] = { { 40, 0 }, { 0, 2000 } };
  printf ("%ld %d %ld\n", f (ts), g (), f (0));
  return 0;
}
