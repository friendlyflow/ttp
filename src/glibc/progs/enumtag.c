/* Copyright (C) 2026 Nico Verrijdt
   This file is part of ttp. It is free software: you can redistribute it
   and/or modify it under the terms of the GNU General Public License as
   published by the Free Software Foundation, version 3 of the License.
   It comes with no warranty. See the file LICENSE for the full text.  */
/* enumtag.c: a typedef of an anonymous enum and a struct tag of the same name, both orders (curl's
   cf-h1-proxy.c: typedef enum { ... } h1_tunnel_state; struct h1_tunnel_state { ... h1_tunnel_state
   tunnel_state; }): in C two names, in ff one; gcc prints 2 16 1 7 3 2 */
#include <stdio.h>
typedef enum { TS_INIT, TS_CONNECT, TS_DONE } tstate;
struct tstate {
  long long sent;
  tstate state;
  int keep;
};
struct rstate { short a, b; };
typedef enum { R_OFF, R_ON, R_BOTH } rstate;
struct holder { struct rstate r; rstate e; };
static int step (struct tstate *ts) { ts->state = ts->state == TS_INIT ? TS_CONNECT : TS_DONE; return ts->state; }
int main (void)
{
  struct tstate ts = { 7, TS_INIT, 3 };
  struct holder h = { { 1, 2 }, R_BOTH };
  step (&ts); step (&ts);
  printf ("%d %d %d %lld %d %d\n", ts.state, (int) sizeof ts, h.r.a, ts.sent, ts.keep, (int) h.e);
  return 0;
}
