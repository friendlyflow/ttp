/* A field of what a call without arguments through a pointer returns
   (OpenSSL's pmeth_lib.c pmeth_func_cmp, ((**b) ())->pkey_id: ttpc "unknown
   name: pkey_id"): csema writes the call one node in a :, then the path,
   : / (b / .) / . / id; and of a call of a function by its name, get ()->id.
   Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
   software under the GNU General Public License, version 3; no warranty.  */
#include <stdio.h>
struct s { int id; int pad; };
static struct s g = { 5, 0 };
static struct s *get (void) { return &g; }
typedef struct s *(*fn) (void);
static fn tab[1] = { get };
static int f1 (void) { return get ()->id; }
static int f2 (fn const *b) { return ((**b) ())->id; }
static int f3 (fn const *b) { return (*b) ()->id; }
static int f4 (fn b) { return b ()->id + (*b) ()->id; }
int main (void) { printf ("%d %d %d %d\n", f1 (), f2 (tab), f3 (tab), f4 (get)); return 0; }
