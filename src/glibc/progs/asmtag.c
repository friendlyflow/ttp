/* Copyright (C) 2026 Nico Verrijdt
   This file is part of ttp. It is free software: you can redistribute it
   and/or modify it under the terms of the GNU General Public License as
   published by the Free Software Foundation, version 3 of the License.
   It comes with no warranty. See the file LICENSE for the full text.  */

/* A C tag named as a function that only glibc's asm defines: struct flock
   beside syscall-template's flock, struct sysinfo beside sysinfo (on
   x86_64 C). The tree names such a tag with its kind word (flock struct,
   csema -X), so the program's call reaches the function, not the record
   (misc's test-errno-linux: flock (-1, LOCK_SH) returned garbage). Both
   used here: the call and the record.  */
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <sys/file.h>
#include <sys/sysinfo.h>

int
main (void)
{
  struct flock fl = { .l_type = F_RDLCK, .l_whence = SEEK_SET };
  struct sysinfo si;
  int r, e;
  errno = 0;
  r = flock (-1, LOCK_SH);
  e = errno;
  printf ("flock %d %s, struct flock %d %d\n", r, e == EBADF ? "EBADF" : "other", fl.l_type == F_RDLCK, sizeof fl.l_start == sizeof (off_t));
  r = sysinfo (&si);
  printf ("sysinfo %d, mem_unit %s\n", r, si.mem_unit > 0 ? "set" : "zero");
  return 0;
}
