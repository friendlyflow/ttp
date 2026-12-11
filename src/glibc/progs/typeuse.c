/* Copyright (C) 2026 Nico Verrijdt
   This file is part of ttp. It is free software: you can redistribute it
   and/or modify it under the terms of the GNU General Public License as
   published by the Free Software Foundation, version 3 of the License.
   It comes with no warranty. See the file LICENSE for the full text.  */

/* Every use of a local and a parameter named as their types (typelocal:
   name'): value, address, path, argument by value and by address, sizeof,
   assignment, a call through a function pointer named as its typedef (tests4:
   argp-parse's struct parser parser; nss_fgetent_r's call of its parameter
   parser). Each must be the renamed one; a bare one is "unknown function".  */
#include <stdio.h>
#include <string.h>
/* a local and a parameter named as their types, in every use */
struct big { int a[4]; };
typedef int (*fn) (int);
static int twice (int x) { return 2 * x; }
static int sum (struct big b) { return b.a[0] + b.a[1] + b.a[2] + b.a[3]; }
static int first (struct big *p) { return p->a[0]; }
static struct big make (int k) { struct big r = { { k, k + 1, k + 2, k + 3 } }; return r; }
static int param (struct big big, fn fn)
{
  /* the parameters: value, address, path, argument, sizeof, assignment, call */
  struct big c = big;
  int s = sum (big) + first (&big) + big.a[3] + (int) sizeof big;
  big = make (10);
  return s + c.a[0] + big.a[0] + fn (4);
}
int main (void)
{
  struct big big = make (1);
  fn fn = twice;
  struct big copy = big;
  int v = sum (big);
  int w = first (&big);
  int x = big.a[2];
  int z = (int) sizeof big;
  big = make (5);
  int y = fn (3);
  int p = param (copy, fn);
  memcpy (&copy, &big, sizeof big);
  printf ("%d %d %d %d %d %d %d %d\n", v, w, x, z, y, big.a[0], copy.a[3], p);
  return 0;
}
