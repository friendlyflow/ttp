/* A call without arguments through a field reached from an address (OpenSSL's ssl_sess.c
   SSL_CONNECTION_GET_SSL (s)->method->get_timeout (), (&s->ssl)->method->get_timeout (): ttpc "a leaf of
   C names no value: ."): csema reads the field in a : of its own, then calls it, : / (: / x / . / f) / .
   Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
   software under the GNU General Public License, version 3; no warranty.  */
#include <stdio.h>
struct meth { long (*get_timeout) (void); long (*twice) (long); };
struct ssl { const struct meth *method; int pad; };
struct conn { struct ssl ssl; int x; };
static long g (void) { return 42; }
static long t (long v) { return 2 * v; }
static const struct meth M = { g, t };
int main (void)
{
  struct conn c, *s = &c;
  c.ssl.method = &M;
  printf ("%ld %ld\n", (&s->ssl)->method->get_timeout (), (&s->ssl)->method->twice (5));
  return 0;
}
