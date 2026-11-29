/* Copyright (C) 2026 Nico Verrijdt
   This file is part of ttp. It is free software: you can redistribute it
   and/or modify it under the terms of the GNU General Public License as
   published by the Free Software Foundation, version 3 of the License.
   It comes with no warranty. See the file LICENSE for the full text.  */

/* A thread cancelled while it waits in read: glibc's SIGCANCEL handler
   unwinds it (__pthread_unwind, libgcc's _Unwind_ForcedUnwind) through
   the signal frame to its cleanup handler. On x86_64 the unwinder knows
   that frame by sigaction's restorer, __restore_rt (mov $15, %rax;
   syscall), when no FDE covers the byte before it: in ff the byte before
   it was another function's, whose FDE took the signal frame for an
   ordinary one (a return address of 7, SIGSEGV in libgcc's
   x86_64_fallback_frame_state; stdio-common's tst-setvbuf2). gcc's prints
   "cleanup 1 canceled 1". */
#include <pthread.h>
#include <stdio.h>
#include <unistd.h>
#include <time.h>

static int fds[2];
static volatile int cleaned, waiting;

static void cleanup (void *p) { cleaned = 1; }
static int reader (void)
{
  char c;
  waiting = 1;
  return read (fds[0], &c, 1);
}

static void *thr (void *p)
{
  pthread_cleanup_push (cleanup, 0);
  reader ();
  pthread_cleanup_pop (0);
  return 0;
}

int main (void)
{
  pthread_t t;
  void *r;
  struct timespec ts = { 0, 200000000 };
  if (pipe (fds)) return 1;
  if (pthread_create (&t, 0, thr, 0)) return 2;
  while (!waiting) nanosleep (&ts, 0);
  nanosleep (&ts, 0);
  pthread_cancel (t);
  pthread_join (t, &r);
  printf ("cleanup %d canceled %d\n", cleaned, r == PTHREAD_CANCELED);
  return 0;
}
