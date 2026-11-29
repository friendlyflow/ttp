/* Copyright (C) 2026 Nico Verrijdt
   This file is part of ttp. It is free software: you can redistribute it
   and/or modify it under the terms of the GNU General Public License as
   published by the Free Software Foundation, version 3 of the License.
   It comes with no warranty. See the file LICENSE for the full text.  */

/* asmx.c: s2ff's x86_64 translation of a line of AT&T assembly, for csema's inline asm (cs/cl_a.c): the
   library the two dev tools share, s2ff itself compiled as one more unit of csema. With no object of GNU
   as to match (s2ff's own way), the form of ttpc's x86_64 words is the shortest of those the line is, as
   GNU as picks by default; of two as short the first in isa/x86_64.dec.ff's order (asmx_x86_tie names
   them). A numeric label (1:, 1f, 1b) is s2ff's .L1 n, n counted from asmx_x86_begin. */
#include "s2ff.c"

static int asmx_on;
static struct str *asmx_err;
/* the forms and definitions, once: 1, or 0 where a file is missing */
long asmx_x86_init (char *shared, char *gnu, char *tables)
{
  if (asmx_on) return 1;
  if (!f_exists (shared) || !f_exists (gnu) || !f_exists (tables)) return 0;
  init_tables ();
  tgt_name = "x86_64";
  shared_f = s_of (shared);
  gnu_f = s_of (gnu);
  tables_f = s_of (tables);
  where = s_of ("an inline asm statement");
  res_init ();
  x86_init ();
  x86_load ();
  xnumeric = h_new ();
  asmx_on = 1;
  return 1;
}
/* a statement's lines begin: its numeric labels counted afresh */
void asmx_x86_begin (void) { xnumeric = h_new (); }
static char *asmx_cstr (struct str *s)
{
  char *c = alloc (s->n + 1);
  long i;
  for (i = 0; i < s->n; i++) c[i] = (char) s->p[i];
  c[s->n] = 0;
  return c;
}
/* the line's words as ff text (two spaces a level; a label first as name:), or 0 (asmx_x86_error says why) */
char *asmx_x86_line (char *line)
{
  struct str *st = s_trim (s_of (line)), *mn, *rest, *t = s_of ("");
  struct vec *pre = v_new (), *outn = v_new (), *ops;
  int ok;
  asmx_err = 0;
  xany_tie = 0;
  while (m (st, "^([.\\w\\$]+):\\s*")) {
    struct str *name = g (1), *x;
    st = s_sub (st, rc[1], st->n);
    if (m (name, "^\\d+$")) {
      long c = h_iv (xnumeric, name) + 1;
      h_set (xnumeric, name, c);
      x = s_of (".L"); s_app (x, name); s_cat (x, " "); s_app (x, s_num (c));
      name = x;
    }
    s_app (t, name);
    s_cat (t, ":\n");
  }
  if (!st->n) return asmx_cstr (t);
  if (!m (st, "^(\\S+)\\s*(.*)$")) { asmx_err = s_of ("not an instruction"); return 0; }
  mn = g (1); rest = g (2);
  while (is_prefix (mn) && m (rest, "^(\\S+)\\s*(.*)$")) { v_push (pre, mn); mn = g (1); rest = g (2); }
  ops = rest->n ? x_split_ops (rest) : v_new ();
  xsoft = 1; xerr = 0; xany = 1;
  ok = translate (mn, ops, 0, 0, 0, pre, outn);
  xany = 0; xsoft = 0;
  if (!ok || xerr) { asmx_err = xerr ? xerr : s_of ("no form of it"); xerr = 0; return 0; }
  s_app (t, write_txt (outn));
  return asmx_cstr (t);
}
char *asmx_x86_error (void) { return asmx_err ? asmx_cstr (asmx_err) : 0; }
/* the forms as short as the last line's (an ambiguity: "mnemonic taken other ..."), or 0 */
char *asmx_x86_tie (void) { return xany_tie ? asmx_cstr (xany_tie) : 0; }
