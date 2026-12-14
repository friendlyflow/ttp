/* Copyright (C) 2026 Nico Verrijdt
   This file is part of ttp. It is free software: you can redistribute it
   and/or modify it under the terms of the GNU General Public License as
   published by the Free Software Foundation, version 3 of the License.
   It comes with no warranty. See the file LICENSE for the full text.  */

/* _FORTIFY_SOURCE's wrappers of more than one return, which gcc inlines
   and csema called the tree's plain function of (no check: debug's
   tst-fortify wrote inet_pton's 16 bytes into a char[2], over the next
   local): inet_pton (a local, an if of three branches, one returning),
   wcscpy and fgets (if ... return; return), fread_unlocked (a loop under
   __builtin_constant_p, never taken), an argument named like the
   wrapper's own local (__sz).  A check that fails is __chk_fail's abort,
   caught here.  And __builtin_constant_p of __builtin_object_size, 1 as
   gcc's: mbsrtowcs (NULL, ..., (size_t) -1, ...) calls the plain function
   (debug's tst-fortify, Bug 29030's check), not the _chk one that fails.  */
#define _FORTIFY_SOURCE 1
#ifndef __OPTIMIZE__
# define __OPTIMIZE__ 1
#endif
#include <arpa/inet.h>
#include <setjmp.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <wchar.h>

static sigjmp_buf env;
static volatile int caught;

static void
handler (int sig)
{
  caught++;
  siglongjmp (env, 1);
}

int
main (void)
{
  char small[2], guard[8] = "guard";
  struct in6_addr a6;
  wchar_t wbuf[4];
  char line[4];
  size_t __sz = 3;
  int r = -1;
  static char text[] = "0123456789\n";
  FILE *f = fmemopen (text, sizeof text - 1, "r");
  signal (SIGABRT, handler);
  if (sigsetjmp (env, 1) == 0)
    r = inet_pton (AF_INET6, "::1", small);
  printf ("inet_pton small: caught %d, %s\n", caught, guard);
  r = inet_pton (AF_INET6, "::1", &a6);
  printf ("inet_pton ok: %d %d\n", r, a6.s6_addr[15]);
  r = inet_pton (AF_UNIX, "x", small);
  printf ("inet_pton other: %d\n", r);
  if (sigsetjmp (env, 1) == 0)
    wcscpy (wbuf, L"abcdef");
  printf ("wcscpy long: caught %d\n", caught);
  wcscpy (wbuf + 1, L"ab");
  printf ("wcscpy ok: %ls\n", wbuf + 1);
  if (sigsetjmp (env, 1) == 0)
    fgets (line, __sz + 4, f);
  printf ("fgets long: caught %d\n", caught);
  if (sigsetjmp (env, 1) == 0)
    fread_unlocked (line, 1, __sz + 4, f);
  printf ("fread_unlocked long: caught %d\n", caught);
  printf ("fgets ok: %s\n", fgets (line, sizeof line, f));
  {
    const char *cp = "HelloWorld";
    mbstate_t st;
    memset (&st, 0, sizeof st);
    printf ("mbsrtowcs NULL: %zu, caught %d\n", mbsrtowcs (NULL, &cp, (size_t) -1, &st), caught);
  }
  return 0;
}
