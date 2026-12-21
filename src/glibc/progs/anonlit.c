/* A struct's compound literal, not constant, holding an anonymous union
   (arm's pthread_mutex_t: __pthread_mutex_s ends in one; resolv's
   resolv_test_start, *obj = (struct resolv_test) { .lock =
   PTHREAD_MUTEX_INITIALIZER, ... }): csema wrote an item for each of the
   union's members, where ttpc takes one place, its first member's, and the
   items after it went one place on (ttpc stopped: "the temporaries ...
   outgrew the room treserve kept for them", "cannot compile: 0"). Now one
   item, the first member's; a member after the first stops csema.
   Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
   software under the GNU General Public License, version 3; no warranty.  */
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <netinet/in.h>

struct link { struct link *next; };
struct ms { int lock; unsigned count; union { int spins; struct link list; }; int kind; };
typedef union { struct ms data; char size[32]; long align; } mtx;
struct s { mtx lock; int a; struct { int x; union { short h; long l; }; } in; };
struct srv { int udp; struct sockaddr_in addr; };
struct cfg { int n; char *names[3]; };
struct t { pthread_mutex_t lock; struct srv servers[3]; struct cfg config; int last; };

static int
take (struct s v)
{
  return v.a + v.lock.data.spins + v.lock.data.kind + v.in.x + v.in.h;
}

int
main (int argc, char **argv)
{
  int bad = 0;
  struct s *p = malloc (sizeof *p);
  *p = (struct s) { .lock = { { 1, 2, { argc + 6 }, 4 } }, .a = argc, .in = { 5, { argc + 1 } } };
  printf ("assigned %d %u %d %d %d %d %d\n", p->lock.data.lock, p->lock.data.count, p->lock.data.spins, p->lock.data.kind, p->a, p->in.x, p->in.h);
  bad |= p->lock.data.spins != 7 || p->lock.data.kind != 4 || p->a != 1 || p->in.h != 2;
  struct s d = (struct s) { { { argc, 0, { 3 }, 9 } }, argc + 1, { argc, { 6 } } };
  printf ("declared %d %d %d %d %d %d\n", d.lock.data.lock, d.lock.data.spins, d.lock.data.kind, d.a, d.in.x, d.in.h);
  bad |= d.lock.data.spins != 3 || d.lock.data.kind != 9 || d.a != 2 || d.in.h != 6;
  int r = take ((struct s) { .lock = { { .spins = argc * 10, .kind = argc } }, .a = argc });
  printf ("passed %d\n", r);
  bad |= r != 12;
  struct cfg config = { .n = argc, .names = { "a" } };
  struct t *q = malloc (sizeof *q);
  *q = (struct t) { .config = config, .lock = PTHREAD_MUTEX_INITIALIZER, .last = argc + 41 };
  bad |= pthread_mutex_lock (&q->lock) != 0 || pthread_mutex_unlock (&q->lock) != 0;
  printf ("mutex %d %s %d %d\n", q->config.n, q->config.names[0], q->servers[2].udp, q->last);
  bad |= q->config.n != 1 || q->last != 42 || q->servers[2].udp != 0;
  return bad;
}
