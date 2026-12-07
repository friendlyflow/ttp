/* tdenum, unit a (liblzma's stream_encoder_mt.c): typedef enum { ... } worker_state
   of five constants.
   Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
   software under the GNU General Public License, version 3; no warranty.  */
typedef enum { THR_IDLE, THR_RUN, THR_FINISH, THR_STOP, THR_EXIT } worker_state;
int a_run (void) { worker_state s = THR_EXIT; return s * 10 + THR_STOP; }
