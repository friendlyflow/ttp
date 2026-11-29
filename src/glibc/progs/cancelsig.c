/* Copyright (C) 2026 Nico Verrijdt
   This file is part of ttp. It is free software: you can redistribute it
   and/or modify it under the terms of the GNU General Public License as
   published by the Free Software Foundation, version 3 of the License.
   It comes with no warranty. See the file LICENSE for the full text.  */

/* A thread cancelled while it waits in read: glibc's SIGCANCEL handler
   unwinds it (__pthread_unwind, libgcc's _Unwind_ForcedUnwind) through
   the signal frame and a frame with a cleanup local (C's cleanup
   attribute, as glibc's _IO_acquire_lock) to its cleanup handler.
   On x86_64 the unwinder knows the signal frame by sigaction's restorer,
   __restore_rt (mov $15, %rax; syscall), when no FDE covers the byte
   before it: in ff it was another function's, whose FDE took the signal
   frame for an ordinary one (SIGSEGV in libgcc's
   x86_64_fallback_frame_state; stdio-common's tst-setvbuf2). On arm the
   unwinder found no .ARM.exidx (glibc's __gnu_Unwind_Find_exidx, which
   libgcc references weakly, was not in the program): end of stack at the
   first frame, so the cleanup local's landing pad never ran (a FILE lock
   kept: tst-freopen7). gcc's (-fexceptions) prints
   "cleanup 1 unlock 7 canceled 1". */
#include <pthread.h>
#include <stdio.h>
#include <unistd.h>
#include <time.h>

static int fds[2];
static volatile int cleaned, waiting, unlocked;

static void cleanup (void *p) { cleaned = 1; }
static void unlock (int *p) { unlocked = *p; }

/* a frame with a cleanup local (C's cleanup attribute, glibc's
   _IO_acquire_lock): the forced unwind runs it, by its landing pad */
static int reader (void)
{
  char c;
  int held __attribute__ ((cleanup (unlock))) = 7;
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
  printf ("cleanup %d unlock %d canceled %d\n", cleaned, unlocked, r == PTHREAD_CANCELED);
  return 0;
}
