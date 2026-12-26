/* Copyright (C) 2026 Nico Verrijdt
   This file is part of ttp. It is free software: you can redistribute it
   and/or modify it under the terms of the GNU General Public License as
   published by the Free Software Foundation, version 3 of the License.
   It comes with no warranty. See the file LICENSE for the full text.  */

/* cparse.c: dev source of tools/cparse.ff */
#include "c.h"
int cparse_main (int argc, char **argv)
{
  long size = 0;
  unsigned char *src;
  struct node *root;
  int print = 0, a = 1, toks = 0;
  /* -x c++: the unit is C++ (lane A-cxx: so far its tokens, -t) */
  if (argc > a + 1 && same ((unsigned char *) argv[a], 2, "-x") && same ((unsigned char *) argv[a + 1], 3, "c++")) { c_lang (1); a += 2; }
  if (argc > a && same ((unsigned char *) argv[a], 2, "-t")) { toks = 1; a++; }
  if (argc > a && same ((unsigned char *) argv[a], 2, "-p")) { print = 1; a++; }
  if (argc != a + 1) { err_str ("usage: cparse [-x c++] [-t | -p] file.i\n"); cp_exit (2); }
  src = cp_file (argv[a], &size);
  if (toks) { c_tokens (src, size, argv[a]); out_flush (); return 0; }
  root = c_parse (src, size, argv[a]);
  if (print) { c_print (root); out_flush (); return 0; }
  nd_layer (root);
  cp_write_ff (root);
  return 0;
}
