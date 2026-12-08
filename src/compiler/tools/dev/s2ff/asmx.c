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

/* ---- aarch64: a small reader of GNU's text, the same words a64.c writes of a .S's object (isa/aarch64.ff's
   names: 64-bit the default, a w suffix for 32 bits, an i before it for an immediate; the operands in field
   order, the destination last; a branch's target rel / label). Only what csema's inline asm meets now (SME's
   load_za: a local label, add w15, w15, 1, cmp w15, w17, bne .L_ldr_loop): local labels, b and b.cond (and
   GNU's bne beq ... without the dot), cbz cbnz, add sub adds subs cmp cmn of registers (shifted, extended) or an
   immediate (lsl #12 too). A
   numeric label (1:, 1f, 1b) is .L1 n, as x86's. Anything else: 0, asmx_a64_error says what. */
static struct hash *anumeric;
static struct str *a64x_err;
void asmx_a64_begin (void) { anumeric = h_new (); }
/* a general register: 1 x (64 bits), 2 w (32), else 0 */
static int a64x_reg (struct str *r)
{
  if (s_is (r, "sp") || s_is (r, "xzr") || s_is (r, "fp") || s_is (r, "lr")) return 1;
  if (s_is (r, "wsp") || s_is (r, "wzr")) return 2;
  if (m (r, "^x([0-9]|[12][0-9]|30)$")) return 1;
  if (m (r, "^w([0-9]|[12][0-9]|30)$")) return 2;
  return 0;
}
/* an immediate (#n, n, 0xn), its decimal text, else 0 */
static struct str *a64x_imm (struct str *o)
{
  struct str *s = o;
  long v = 0, i = 0, neg = 0;
  if (s->n && s->p[0] == '#') s = s_sub (s, 1, s->n);
  if (s->n && s->p[0] == '-') { neg = 1; s = s_sub (s, 1, s->n); }
  if (!s->n) return 0;
  if (s->n > 2 && s->p[0] == '0' && (s->p[1] == 'x' || s->p[1] == 'X')) {
    for (i = 2; i < s->n; i++) { if (!is_xdigit (s->p[i])) return 0; v = v * 16 + hexv (s->p[i]); }
  } else {
    for (i = 0; i < s->n; i++) { if (!is_digit (s->p[i])) return 0; v = v * 10 + (s->p[i] - '0'); }
  }
  return s_num (neg ? -v : v);
}
/* a branch's target: a label's name (a numeric one's .L1 n, 1f the next, 1b the last), else 0 */
static struct str *a64x_target (struct str *t)
{
  if (m (t, "^(\\d+)([fb])$")) {
    struct str *n = g (1), *x = s_of (".L");
    long c = h_iv (anumeric, n) + (s_is (g (2), "f") ? 1 : 0);
    s_app (x, n); s_cat (x, " "); s_app (x, s_num (c));
    return x;
  }
  if (m (t, "^[.\\w$]+$")) return t;
  return 0;
}
static void a64x_word (struct str *t, char *w) { s_cat (t, w); s_cat (t, "\n"); }
static void a64x_op (struct str *t, struct str *o) { s_cat (t, "  "); s_app (t, o); s_cat (t, "\n"); }
static void a64x_rel (struct str *t, struct str *l) { s_cat (t, "  rel\n    "); s_app (t, l); s_cat (t, "\n"); }
char *asmx_a64_line (char *line)
{
  struct str *st = s_trim (s_of (line)), *t = s_of (""), *mn, *rest, *w;
  struct vec *ops;
  static char *conds[] = { "eq", "ne", "cs", "hs", "cc", "lo", "mi", "pl", "vs", "vc", "hi", "ls", "ge", "lt", "gt", "le", "al", "nv", 0 };
  long i;
  a64x_err = 0;
  if (!anumeric) anumeric = h_new ();
  while (m (st, "^([.\\w$]+):\\s*")) {
    struct str *name = g (1);
    st = s_sub (st, rc[1], st->n);
    if (m (name, "^\\d+$")) {
      long c = h_iv (anumeric, name) + 1;
      struct str *x = s_of (".L");
      h_set (anumeric, name, c);
      s_app (x, name); s_cat (x, " "); s_app (x, s_num (c));
      name = x;
    }
    s_app (t, name);
    s_cat (t, ":\n");
  }
  if (!st->n) return asmx_cstr (t);
  if (!m (st, "^(\\S+)\\s*(.*)$")) { a64x_err = s_of ("not an instruction"); return 0; }
  mn = s_lc (g (1)); rest = g (2);
  ops = rest->n ? split_ops (rest) : v_new ();
  /* b, b.cond, bcond */
  if (s_is (mn, "b") || m (mn, "^b\\.?([a-z][a-z])$")) {
    struct str *cond = s_is (mn, "b") ? 0 : g (1), *l;
    int ok = !cond;
    for (i = 0; cond && conds[i]; i++) if (s_is (cond, conds[i])) ok = 1;
    if (!ok || ops->n != 1 || !(l = a64x_target (ops->v[0]))) { a64x_err = s_of ("a branch of that form"); return 0; }
    w = s_of ("b");
    if (cond) { s_cat (w, "."); s_app (w, cond); }
    s_app (t, w); s_cat (t, "\n");
    a64x_rel (t, l);
    return asmx_cstr (t);
  }
  /* cbz cbnz rt, label */
  if (s_is (mn, "cbz") || s_is (mn, "cbnz")) {
    int k = ops->n == 2 ? a64x_reg (ops->v[0]) : 0;
    struct str *l = ops->n == 2 ? a64x_target (ops->v[1]) : 0;
    if (!k || !l) { a64x_err = s_of ("a compare and branch of that form"); return 0; }
    w = s_dup (mn);
    if (k == 2) s_cat (w, "w");
    s_app (t, w); s_cat (t, "\n");
    a64x_rel (t, l);
    a64x_op (t, ops->v[0]);
    return asmx_cstr (t);
  }
  /* add sub adds subs rd, rn, (rm [, shift #n | , extend [#n]] | #imm [, lsl #12]); cmp cmn rn, ...: subs adds of
     xzr/wzr. A register form whose rd or rn is sp is the extended one (uxtx, uxtw for w), as GNU's: add sp, x4, x0 is
     add.ext x0 3 0 x4 sp */
  if (s_is (mn, "add") || s_is (mn, "sub") || s_is (mn, "adds") || s_is (mn, "subs") || s_is (mn, "cmp") || s_is (mn, "cmn")) {
    int cmp = s_is (mn, "cmp") || s_is (mn, "cmn");
    long base = cmp ? 0 : 1, nm;
    struct str *rd, *rn, *x, *imm, *ext = 0, *sh = 0, *amt = 0;
    int kd, kn, kx, setf, issp;
    static char *shifts[] = { "lsl", "lsr", "asr", 0 };
    static char *exts[] = { "uxtb", "uxth", "uxtw", "uxtx", "sxtb", "sxth", "sxtw", "sxtx", 0 };
    nm = ops->n - base;
    if (nm != 2 && nm != 3) { a64x_err = s_of ("operands of that number"); return 0; }
    rn = ops->v[base];
    x = ops->v[base + 1];
    kn = a64x_reg (rn);
    setf = s_is (mn, "adds") || s_is (mn, "subs") || cmp;
    rd = cmp ? s_of (kn == 2 ? "wzr" : "xzr") : ops->v[0];
    kd = a64x_reg (rd);
    kx = a64x_reg (x);
    imm = kx ? 0 : a64x_imm (x);
    if (nm == 3) {
      struct str *o = ops->v[base + 2];
      long q;
      if (!m (o, "^([a-z]+)\\s*(#?\\s*(\\S+))?$")) { a64x_err = s_of ("a shift or an extension of that form"); return 0; }
      {
        struct str *op = g (1), *n = g (3);
        for (q = 0; shifts[q]; q++) if (s_is (op, shifts[q])) sh = s_num (q);
        for (q = 0; exts[q]; q++) if (s_is (op, exts[q])) ext = s_num (q);
        if (!sh && !ext) { a64x_err = s_of ("a shift or an extension of that form"); return 0; }
        amt = n ? a64x_imm (n) : s_of ("0");
        if (!amt) { a64x_err = s_of ("a shift amount of that form"); return 0; }
      }
    }
    issp = s_is (rd, "sp") || s_is (rd, "wsp") || s_is (rn, "sp") || s_is (rn, "wsp");
    /* (an extension's rm: w for uxtb ... uxtw, sxtb ... sxtw, of either width) */
    if (!kd || !kn || (kd != kn && !(s_is (rd, "sp") || s_is (rn, "sp"))) || (kx && kx != kn && !ext) || (!kx && !imm)) { a64x_err = s_of ("registers or an immediate of that form"); return 0; }
    w = s_is (mn, "cmp") ? s_of ("subs") : s_is (mn, "cmn") ? s_of ("adds") : s_dup (mn);
    if (imm) {
      long v = 0;
      if (ext || (sh && !(s_is (sh, "0") && s_is (amt, "12")))) { a64x_err = s_of ("an immediate shifted otherwise than lsl #12"); return 0; }
      if (imm->p[0] == '-') {
        imm = s_sub (imm, 1, imm->n);
        if (m (w, "^add")) w = ssub (w, "^add", "", "sub"); else w = ssub (w, "^sub", "", "add");
      }
      for (i = 0; i < imm->n; i++) v = v * 10 + (imm->p[i] - '0');
      if (v > 4095) { a64x_err = s_of ("an immediate over 4095"); return 0; }
      s_cat (w, "i");
      if (kn == 2) s_cat (w, "w");
      if (sh) { s_cat (w, ".lsl12"); imm = s_num (v * 4096); }
      s_app (t, w); s_cat (t, "\n");
      a64x_op (t, imm);
      a64x_op (t, rn);
      a64x_op (t, rd);
      return asmx_cstr (t);
    }
    if (kn == 2) s_cat (w, "w");
    /* (sp: the extended form, lsl #n there uxtx / uxtw #n) */
    if (!ext && issp && !(sh && !s_is (sh, "0"))) { ext = s_num (kn == 2 ? 2 : 3); if (!amt) amt = s_of ("0"); sh = 0; }
    if (ext) {
      s_cat (w, ".ext");
      s_app (t, w); s_cat (t, "\n");
      a64x_op (t, x);
      a64x_op (t, ext);
      a64x_op (t, amt ? amt : s_of ("0"));
      a64x_op (t, rn);
      a64x_op (t, rd);
      return asmx_cstr (t);
    }
    if (sh) {
      s_cat (w, ".sh");
      s_app (t, w); s_cat (t, "\n");
      a64x_op (t, sh);
      a64x_op (t, x);
      a64x_op (t, amt);
      a64x_op (t, rn);
      a64x_op (t, rd);
      return asmx_cstr (t);
    }
    (void) setf;
    s_app (t, w); s_cat (t, "\n");
    a64x_op (t, x);
    a64x_op (t, rn);
    a64x_op (t, rd);
    return asmx_cstr (t);
  }
  a64x_err = s_of ("no reading of that instruction");
  return 0;
}
char *asmx_a64_error (void) { return a64x_err ? asmx_cstr (a64x_err) : 0; }
