/* tdenum, unit b (liblzma's stream_decoder_mt.c): the typedef's name again, of
   three constants, THR_EXIT of another value: this unit's own enum; main.
   Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
   software under the GNU General Public License, version 3; no warranty.  */
#include <stdio.h>
typedef enum { THR_IDLE, THR_RUN, THR_EXIT } worker_state;
struct worker { worker_state state; int id; };
extern int a_run (void);
static int b_run (struct worker *w) { w->state = THR_EXIT; return w->state * 10 + THR_RUN; }
int main (void) { struct worker w = { THR_IDLE, 0 }; printf ("a: %d\nb: %d\n", a_run (), b_run (&w)); return 0; }
