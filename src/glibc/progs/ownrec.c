/* Two functions of one unit, each with its own struct vet, a list through its next and prev (libtasn1's
   coding.c _asn1_ordering_set and _asn1_ordering_set_of: ttpc "unknown name: next"): csema writes each
   record's fields of its function's own vet, not the other function's.
   Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
   software under the GNU General Public License, version 3; no warranty.  */
#include <stdio.h>
#include <stdlib.h>
static int f1 (int n)
{
  struct vet { int end; unsigned long value; struct vet *next, *prev; };
  struct vet *first = 0, *last = 0, *p;
  int i, s = 0;
  for (i = 0; i < n; i++) {
    p = malloc (sizeof *p); p->end = i; p->value = i * 3; p->next = 0; p->prev = last;
    if (last) last->next = p; else first = p;
    last = p;
  }
  for (p = last; p && p->prev; p = p->prev) s += (int) p->prev->next->value;
  while (first) { p = first->next; free (first); first = p; }
  return s;
}
static int f2 (int n)
{
  struct vet { unsigned char *ptr; int count; struct vet *next, *prev; };
  struct vet *first = 0, *last = 0, *p;
  int i, s = 0;
  for (i = 0; i < n; i++) {
    p = malloc (sizeof *p); p->count = i * 7; p->ptr = 0; p->next = 0; p->prev = last;
    if (last) last->next = p; else first = p;
    last = p;
  }
  for (p = last; p && p->prev; p = p->prev) s += p->prev->next->count;
  while (first) { p = first->next; free (first); first = p; }
  return s;
}
int main (void) { printf ("%d %d\n", f1 (6), f2 (5)); return 0; }
