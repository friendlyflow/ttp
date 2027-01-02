/* Copyright (C) 2026 Nico Verrijdt
   This file is part of ttp. It is free software: you can redistribute it
   and/or modify it under the terms of the GNU General Public License as
   published by the Free Software Foundation, version 3 of the License.
   It comes with no warranty. See the file LICENSE for the full text.  */

/* cs_d.c (in cs.c): declarations, statements, the dump, the unit */

/* ---- the dump ---- */
/* a line: its kind, then its fields (a space between them; for the tree a tab, each line indented by its depth) */
static void cl_local_name (unsigned char *p, long n);
static void cl_begin (void);
static void cl_run (void);
static void cs_o_str (char *s) { cs_b_str (&T->out, s); }
static void cs_o_sep (void) { cs_b_byte (&T->out, T->tree ? '\t' : ' '); }
static void cs_o_kind (char *s) { long i = 0; if (T->tree) while (i < T->depth) { cs_b_str (&T->out, "  "); i++; } cs_b_str (&T->out, s); }
static void cs_o_f (char *s) { cs_o_sep (); cs_b_str (&T->out, s); }
static void cs_o_ty (struct cs_ty *t) { cs_o_sep (); cs_p_ty (&T->out, t, 0); }
static void cs_o_name (unsigned char *p, long n) { cs_o_sep (); if (p && n) cs_b_bytes (&T->out, p, n); else cs_b_byte (&T->out, '-'); }
static void cs_o_vc (struct cs_ex *e) { cs_o_f (cs_pick (e->lv, "lvalue", "prvalue")); cs_o_str ("\n"); }
static void cs_o_val (long long v, struct cs_ty *t)
{
  cs_o_sep ();
  if (cs_is_int (t) && !cs_is_signed (t)) cs_b_ull (&T->out, (unsigned long long) v); else cs_b_ll (&T->out, v);
}
/* lines made at depth 0, at depth d (a statement expression's) */
static void cs_o_lines (unsigned char *p, long n, long d)
{
  long i = 0;
  while (i < n) {
    long k = 0;
    if (T->tree) while (k < d) { cs_b_str (&T->out, "  "); k++; }
    while (i < n && p[i] != '\n') { cs_b_byte (&T->out, p[i]); i++; }
    cs_b_byte (&T->out, '\n');
    i++;
  }
}
static void cs_dump_ex (struct cs_ex *e)
{
  long i = 0;
  int k = e->k;
  if (!T->dump) return;
  if (k == E_ICE || k == E_CAST) { cs_o_kind (cs_pick (k == E_ICE, "ICE", "CAST")); cs_o_f (ckname[e->op]); cs_o_ty (e->t); cs_o_vc (e); }
  else if (k == E_REF) { cs_o_kind ("REF"); cs_o_name (e->name, e->nlen); cs_o_ty (e->t); cs_o_vc (e); }
  else if (k == E_INT) { cs_o_kind ("INT"); cs_o_val (e->val, e->t); cs_o_ty (e->t); cs_o_str ("\n"); }
  else if (k == E_CHR) { cs_o_kind ("CHR"); cs_o_sep (); cs_b_ull (&T->out, (unsigned long long) e->val); cs_o_ty (e->t); cs_o_str ("\n"); }
  else if (k == E_FLT) { cs_o_kind ("FLT"); cs_o_ty (e->t); cs_o_str ("\n"); }
  else if (k == E_FIX) { cs_o_kind ("FIX"); cs_o_sep (); cs_fix_text (&T->out, (unsigned long long) e->val, cs_fix_scale (e->t)); cs_o_ty (e->t); cs_o_str ("\n"); }
  else if (k == E_STR) { cs_o_kind ("STR"); cs_o_ty (e->t); cs_o_vc (e); }
  else if (k == E_UN) { cs_o_kind ("UN"); cs_o_name (e->name, e->nlen); cs_o_ty (e->t); cs_o_vc (e); }
  else if (k == E_BIN) { cs_o_kind ("BIN"); cs_o_name (e->name, e->nlen); cs_o_ty (e->t); cs_o_vc (e); }
  else if (k == E_CASS) { cs_o_kind ("CASS"); cs_o_name (e->name, e->nlen); cs_o_ty (e->t); cs_o_f (cs_pick (e->lv, "lvalue", "prvalue")); cs_o_ty (e->lhsty); cs_o_ty (e->resty); cs_o_str ("\n"); }
  else if (k == E_GENERIC) { cs_o_kind ("GENERIC"); cs_o_ty (e->t); cs_o_vc (e); }
  else if (k == E_COND) { cs_o_kind ("COND"); cs_o_ty (e->t); cs_o_vc (e); }
  else if (k == E_BCOND) {
    cs_o_kind ("BCOND"); cs_o_ty (e->t); cs_o_vc (e);
    cs_dump_ex (e->kid[0]);
    cs_dump_ex (e->kid[1]);
    cs_dump_ex (e->kid[2]);
    cs_dump_ex (e->kid[3]);
    return;
  }
  else if (k == E_OVE) { cs_o_kind ("OVE"); cs_o_ty (e->t); cs_o_vc (e); return; }
  else if (k == E_CALL) { cs_o_kind ("CALL"); cs_o_ty (e->t); cs_o_vc (e); }
  else if (k == E_MEM) { cs_o_kind ("MEM"); cs_o_name (e->name, e->nlen); cs_o_f (cs_pick (e->arrow, "->", ".")); cs_o_ty (e->t); cs_o_vc (e); }
  else if (k == E_IDX) { cs_o_kind ("IDX"); cs_o_ty (e->t); cs_o_vc (e); }
  else if (k == E_SIZEOF) { cs_o_kind ("SIZEOF"); cs_o_name (e->name, e->nlen); cs_o_ty (e->t); if (e->lhsty) cs_o_ty (e->lhsty); cs_o_str ("\n"); }
  else if (k == E_CONST) {
    long long v = 0;
    cs_o_kind ("CONST");
    if (!e->isnull && cs_eval (e->kid[0], &v)) cs_o_val (cs_wrap (v, e->t), e->t); else cs_o_f ("-");
    cs_o_ty (e->t); cs_o_vc (e);
  }
  else if (k == E_INIT) { cs_o_kind ("INIT"); cs_o_ty (e->t); cs_o_vc (e); }
  else if (k == E_IVI) { cs_o_kind ("IVI"); cs_o_ty (e->t); cs_o_str ("\n"); }
  else if (k == E_CLIT) { cs_o_kind ("CLIT"); cs_o_ty (e->t); cs_o_vc (e); }
  else if (k == E_STMTX) { cs_o_kind ("STMTX"); cs_o_ty (e->t); cs_o_vc (e); cs_o_lines (e->text, e->tlen, T->depth + 1); return; }
  else if (k == E_OFFSETOF) { cs_o_kind ("OFFSETOF"); cs_o_ty (e->t); cs_o_str ("\n"); }
  else if (k == E_VAARG) { cs_o_kind ("VAARG"); cs_o_ty (e->t); cs_o_vc (e); }
  else if (k == E_PREDEF) { cs_o_kind ("PREDEF"); cs_o_name (e->name, e->nlen); cs_o_ty (e->t); cs_o_vc (e); }
  else if (k == E_ADDRLABEL) { cs_o_kind ("ADDRLABEL"); cs_o_ty (e->t); cs_o_str ("\n"); }
  else if (k == E_ATOMIC) { cs_o_kind ("ATOMIC"); cs_o_name (e->name, e->nlen); cs_o_ty (e->t); cs_o_vc (e); }
  else if (k == E_TRAIT) { cs_o_kind ("TRAIT"); cs_o_ty (e->t); cs_o_str ("\n"); }
  T->depth++;
  /* (an index swapped, C's i[p] (op 1): its lines in the source's order, as clang's) */
  if (k == E_IDX && e->op == 1 && e->nk == 2) { cs_dump_ex (e->kid[1]); cs_dump_ex (e->kid[0]); i = 2; }
  while (i < e->nk) { cs_dump_ex (e->kid[i]); i++; }
  T->depth--;
}
static void cs_dump_in (struct cs_ex *e) { T->depth++; cs_dump_ex (e); T->depth--; }
static void cs_o_decl (char *k, unsigned char *p, long n, struct cs_ty *t, int sc)
{
  if (!T->dump) return;
  cs_o_kind (k);
  cs_o_name (p, n);
  if (t) cs_o_ty (t);
  if (sc == SC_EXTERN) cs_o_f ("extern");
  else if (sc == SC_STATIC) cs_o_f ("static");
  else if (sc == SC_REGISTER) cs_o_f ("register");
  else if (sc == SC_AUTO) cs_o_f ("auto");
  cs_o_str ("\n");
}
static struct cs_ex *cs_constant (struct cs_ex *x)
{
  struct cs_ex *c = cs_mk1 (E_CONST, x->t, x->lv, x);
  return c;
}

/* ---- attributes ---- */
static int cs_attr_is (struct node *t, char *name)
{
  /* the name with or without its __ on both sides */
  long n = cstrlen (name);
  if (same (t->text, t->len, name)) return 1;
  return t->len == n + 4 && t->text[0] == '_' && t->text[1] == '_' && t->text[t->len - 1] == '_' && t->text[t->len - 2] == '_' && same (t->text + 2, n, name);
}
static struct cs_ty *cs_attr_type (struct node *a, long *i, long end);
static long long cs_attr_expr (struct node *a, long *i, long end);
static long long cs_attr_term (struct node *a, long *i, long end)
{
  struct node *t;
  long long v = 0;
  if (*i >= end) return 0;
  t = a->kids[*i];
  if (cs_is (t, "(")) { (*i)++; v = cs_attr_expr (a, i, end); if (*i < end && cs_is (a->kids[*i], ")")) (*i)++; return v; }
  if (cs_is (t, "sizeof") || cs_is (t, "__alignof__") || cs_is (t, "__alignof") || cs_is (t, "_Alignof") || cs_is (t, "alignof")) {
    int isal = !cs_is (t, "sizeof");
    struct cs_ty *ty;
    (*i)++;
    if (*i < end && cs_is (a->kids[*i], "(")) {
      long depth = 0, j = *i;
      (*i)++;
      ty = cs_attr_type (a, i, end);
      while (j < end) { if (cs_is (a->kids[j], "(")) depth++; if (cs_is (a->kids[j], ")")) { depth--; if (depth == 0) break; } j++; }
      *i = j + 1;
      return isal ? cs_ty_align (ty) : cs_ty_size (ty);
    }
    return 0;
  }
  if (cs_is (t, "-")) { (*i)++; return -cs_attr_term (a, i, end); }
  if (t->len && t->text[0] >= '0' && t->text[0] <= '9') { struct cs_ex *x = cs_num_lit (t); (*i)++; return x->val; }
  if (cs_is_ident (t)) {
    struct cs_decl *d = cs_nlook (t->text, t->len, 0);
    (*i)++;
    if (d && d->k == DK_ENUMC) return d->val;
    return 0;
  }
  (*i)++;
  return 0;
}
static long long cs_attr_expr (struct node *a, long *i, long end)
{
  long long v = cs_attr_term (a, i, end);
  while (*i < end) {
    struct node *o = a->kids[*i];
    if (cs_is (o, "*")) { (*i)++; v = v * cs_attr_term (a, i, end); }
    else if (cs_is (o, "/")) { long long d; (*i)++; d = cs_attr_term (a, i, end); v = d ? v / d : 0; }
    else if (cs_is (o, "+")) { (*i)++; v = v + cs_attr_term (a, i, end); }
    else if (cs_is (o, "-")) { (*i)++; v = v - cs_attr_term (a, i, end); }
    else if (cs_is (o, "<<")) { (*i)++; v = v << cs_attr_term (a, i, end); }
    else break;
  }
  return v;
}
static struct cs_ty *cs_basic_of (int *cnt, int sg, int uns, int lng);
static struct cs_ty *cs_attr_type (struct node *a, long *i, long end)
{
  int cnt[16];
  int sg = 0, uns = 0, lng = 0, k = 0;
  struct cs_ty *t = 0;
  while (k < 16) cnt[k++] = 0;
  while (*i < end && !cs_is (a->kids[*i], ")") && !cs_is (a->kids[*i], "*")) {
    struct node *w = a->kids[*i];
    if (cs_is (w, "struct") || cs_is (w, "union")) {
      struct cs_rec *r;
      (*i)++;
      r = cs_lookup (a->kids[*i]->text, a->kids[*i]->len, 1);
      if (r) { t = cs_ty_new (r->k); t->rec = r; }
    }
    else if (cs_is (w, "unsigned")) uns = 1;
    else if (cs_is (w, "signed") || cs_is (w, "__signed__")) sg = 1;
    else if (cs_is (w, "long")) lng++;
    else if (cs_is (w, "char")) cnt[1] = 1;
    else if (cs_is (w, "short")) cnt[2] = 1;
    else if (cs_is (w, "int")) cnt[3] = 1;
    else if (cs_is (w, "float")) cnt[4] = 1;
    else if (cs_is (w, "double")) cnt[5] = 1;
    else if (cs_is (w, "void")) cnt[6] = 1;
    else if (cs_is (w, "_Bool")) cnt[7] = 1;
    else if (cs_is (w, "__int128")) cnt[8] = 1;
    else if (cs_is (w, "const") || cs_is (w, "volatile")) ;
    else {
      struct cs_decl *d = cs_nlook (w->text, w->len, 0);
      if (d && d->k == DK_TYPEDEF) t = d->t;
    }
    (*i)++;
  }
  if (!t) t = cs_basic_of (cnt, sg, uns, lng);
  while (*i < end && cs_is (a->kids[*i], "*")) { t = cs_ptr_to (t); (*i)++; }
  return t;
}
static int cs_mode_of (struct node *w)
{
  unsigned char *p = w->text;
  long n = w->len;
  if (n >= 4 && p[0] == '_' && p[1] == '_' && p[n - 1] == '_' && p[n - 2] == '_') { p += 2; n -= 4; }
  if (same (p, n, "QI")) return 8;
  if (same (p, n, "HI")) return 16;
  if (same (p, n, "SI")) return 32;
  if (same (p, n, "DI")) return 64;
  if (same (p, n, "TI")) return 128;
  if (same (p, n, "word") || same (p, n, "pointer") || same (p, n, "libgcc_cmp_return") || same (p, n, "libgcc_shift_count") || same (p, n, "unwind_word")) return T->lbytes * 8;
  if (same (p, n, "byte")) return 8;
  if (same (p, n, "BF")) return -17;
  if (same (p, n, "SF")) return -32;
  if (same (p, n, "DF")) return -64;
  if (same (p, n, "TF") || same (p, n, "KF")) return -128;
  if (same (p, n, "XF")) return -80;
  if (same (p, n, "HF")) return -16;
  if (same (p, n, "HC")) return -1016;
  if (same (p, n, "SC")) return -1032;
  if (same (p, n, "DC")) return -1064;
  if (same (p, n, "TC") || same (p, n, "KC")) return -1128;
  if (same (p, n, "XC")) return -1080;
  /* (fixed point's, arm's fixed-bit.c: 1000 + its code; DQ and UDQ, which clang has no type of, long long as clangfix.pl gives c2ff) */
  if (same (p, n, "QQ")) return 1000;
  if (same (p, n, "HQ")) return 1001;
  if (same (p, n, "SQ")) return 1002;
  if (same (p, n, "HA")) return 1003;
  if (same (p, n, "SA")) return 1004;
  if (same (p, n, "DA")) return 1005;
  if (same (p, n, "UQQ")) return 1006;
  if (same (p, n, "UHQ")) return 1007;
  if (same (p, n, "USQ")) return 1008;
  if (same (p, n, "UHA")) return 1009;
  if (same (p, n, "USA")) return 1010;
  if (same (p, n, "UDA")) return 1011;
  if (same (p, n, "DQ")) return 1100;
  if (same (p, n, "UDQ")) return 1101;
  return 0;
}
/* an attribute's argument as text: a name, or its strings without their quotes, joined */
static int cs_avx_of (char *s);
static char *cs_attr_text (struct node *a, long s, long e)
{
  struct cs_buf b;
  cs_b_init (&b);
  while (s < e) {
    struct cs_buf t;
    long i = 0, n;
    /* (a text of several tokens: asm ("" "fopen64"), __REDIRECT's) */
    if (cs_is (a->kids[s], "str")) {
      long m = 0;
      while (m < a->kids[s]->count) {
        i = 0;
        cs_b_init (&t);
        cs_tok_bytes (a->kids[s]->kids[m], &t);
        n = t.n;
        if (n >= 2 && t.p[0] == '"') { i = 1; n = n - 1; }
        while (i < n) { cs_b_byte (&b, t.p[i]); i++; }
        m++;
      }
      s++;
      continue;
    }
    cs_b_init (&t);
    cs_tok_bytes (a->kids[s], &t);
    n = t.n;
    if (n >= 2 && t.p[0] == '"') { i = 1; n = n - 1; }
    while (i < n) { cs_b_byte (&b, t.p[i]); i++; }
    s++;
  }
  cs_b_byte (&b, 0);
  return (char *) b.p;
}
/* an __attribute__ ((...))'s attributes into sp */
static void cs_attrs (struct node *a, struct cs_spec *spc)
{
  long i = 0, n = a->count;
  if (!cs_is (a, "__attribute__")) return;
  while (i < n) {
    struct node *w = a->kids[i];
    long s = i + 1, e = s, depth = 0;
    if (s < n && cs_is (a->kids[s], "(")) {
      e = s;
      while (e < n) { if (cs_is (a->kids[e], "(")) depth++; if (cs_is (a->kids[e], ")")) { depth--; if (depth == 0) break; } e++; }
    } else e = s - 1;
    if (cs_attr_is (w, "aligned")) {
      if (e > s) { long j = s + 1; spc->algn = cs_attr_expr (a, &j, e); } else spc->algn = T->maxalign;
      if (!spc->hasaln || spc->algn > spc->alnmax) spc->alnmax = spc->algn;
      spc->hasaln = 1;
    }
    else if (cs_attr_is (w, "weak")) spc->weak = 1;
    else if (cs_attr_is (w, "used")) spc->used = 1;
    else if (cs_attr_is (w, "always_inline")) spc->ainl = 1;
    else if (cs_attr_is (w, "pcs")) spc->pcs = 1;
    else if (cs_attr_is (w, "target") && e > s) { int m = cs_avx_of (cs_attr_text (a, s + 1, e)); if (m > spc->avx) spc->avx = m; }
    else if (cs_attr_is (w, "error")) spc->err = 1;
    else if (cs_attr_is (w, "alias") && e > s) spc->aliasee = cs_attr_text (a, s + 1, e);
    else if (cs_attr_is (w, "ifunc") && e > s) spc->ifunc = cs_attr_text (a, s + 1, e);
    else if (cs_attr_is (w, "section") && e > s) spc->section = cs_attr_text (a, s + 1, e);
    else if (cs_attr_is (w, "cleanup") && e > s) spc->cleanup = cs_attr_text (a, s + 1, e);
    else if (cs_attr_is (w, "constructor") || cs_attr_is (w, "destructor")) {
      spc->ctor = cs_attr_is (w, "constructor") ? 1 : 2;
      spc->ctorprio = -1;
      if (e > s) { long j = s + 1; spc->ctorprio = cs_attr_expr (a, &j, e); }
    }
    else if (cs_attr_is (w, "packed")) spc->packed = 1;
    else if (cs_attr_is (w, "noreturn")) spc->noret = 1;
    else if (cs_attr_is (w, "transparent_union")) spc->transparent = 1;
    else if (cs_attr_is (w, "mode") && e > s) spc->mode = cs_mode_of (a->kids[s + 1]);
    else if (cs_attr_is (w, "vector_size") && e > s) { long j = s + 1; spc->vec = cs_attr_expr (a, &j, e); }
    else if (cs_attr_is (w, "overloadable")) spc->thr |= 2;
    i = e + 1;
    while (i < n && cs_is (a->kids[i], ",")) i++;
  }
}

/* ---- specifiers ---- */
static struct cs_ty *cs_type_of_specs (struct node *s, struct cs_spec *spc);
static struct cs_ty *cs_declarator (struct node *d, struct cs_ty *t, struct cs_dinfo *dinf, struct cs_spec *spc);
static void cs_declare (struct cs_spec *spc, struct node *id, int where);
static void cs_using (struct node *q);
static void cs_using_dir (struct node *nm);
static void cs_declare1 (struct cs_spec *spc, struct node *id, int where, struct cs_dinfo *dp, struct cs_spec *dap, struct cs_ty *t, struct node *init, struct node *cargs, unsigned char *own, long on);
static void cs_layout_and_dump (struct cs_rec *r);
static struct cs_ty *cx_inst_of (struct node *w);
static void cx_tmpl_note (struct node *n);
static void cx_inst_finish (void);
static struct cs_ty *cs_basic_of (int *cnt, int sg, int uns, int lng)
{
  /* cnt: 1 char 2 short 3 int 4 float 5 double 6 void 7 bool 8 int128 9 complex 10 _Fract 11 _Accum 12 _Sat */
  struct cs_ty *t;
  int k;
  if (cnt[6]) return cs_basic (TY_VOID);
  if (cnt[10] || cnt[11]) {
    int s = 1;
    if (cnt[2]) s = 0;
    if (lng) s = 2;
    return cs_fix_ty (s + 3 * cnt[11] + 6 * uns + 12 * cnt[12]);
  }
  if (cnt[7]) return cs_basic (TY_BOOL);
  if (cnt[1]) k = uns ? TY_UCHAR : sg ? TY_SCHAR : TY_CHAR;
  else if (cnt[2]) k = uns ? TY_USHORT : TY_SHORT;
  else if (cnt[8]) k = uns ? TY_UINT128 : TY_INT128;
  else if (cnt[4]) k = TY_FLOAT;
  else if (cnt[5]) k = lng ? TY_LDOUBLE : TY_DOUBLE;
  else if (lng >= 2) k = uns ? TY_ULLONG : TY_LLONG;
  else if (lng == 1) k = uns ? TY_ULONG : TY_LONG;
  else k = uns ? TY_UINT : TY_INT;
  t = cs_basic (k);
  if (cnt[9]) { struct cs_ty *c = cs_ty_new (TY_COMPLEX); c->to = (cnt[4] || cnt[5]) ? t : (cnt[1] || cnt[2] || cnt[3] || lng || uns || sg || cnt[8]) ? t : cs_basic (TY_DOUBLE); t = c; }
  return t;
}
static struct cs_ty *cs_mode_type (struct cs_ty *t, int m)
{
  int uns = cs_is_int (t) && !cs_is_signed (t);
  if (m == 1100) return cs_basic (TY_LLONG);
  if (m == 1101) return cs_basic (TY_ULLONG);
  if (m >= 1000) return cs_fix_ty (m - 1000);
  if (m > 0) {
    if (m == 8) return cs_basic (uns ? TY_UCHAR : TY_SCHAR);
    if (m == 16) return cs_basic (uns ? TY_USHORT : TY_SHORT);
    if (m == 32) return cs_basic (uns ? TY_UINT : TY_INT);
    if (m == 64) return cs_basic (T->lbytes == 8 ? (uns ? TY_ULONG : TY_LONG) : (uns ? TY_ULLONG : TY_LLONG));
    if (m == 128) return cs_basic (uns ? TY_UINT128 : TY_INT128);
  } else {
    int c = m < 0 - 1000, b = 0 - m;
    if (c) b = 0 - m - 1000;
    struct cs_ty *r = b == 32 ? cs_basic (TY_FLOAT) : b == 64 ? cs_basic (TY_DOUBLE) : b == 16 ? cs_basic (TY_FLOAT16) : b == 17 ? cs_basic (TY_BF16)
      : b == 80 ? cs_basic (TY_LDOUBLE) : T->target == 1 ? cs_basic (TY_FLOAT128) : cs_basic (TY_LDOUBLE);
    if (c) { struct cs_ty *x = cs_ty_new (TY_COMPLEX); x->to = r; return x; }
    return r;
  }
  return t;
}
static struct cs_ty *cs_rec_spec (struct node *n, struct cs_spec *spc, int alone);
static struct cs_ty *cs_rec_ty (struct cs_rec *r);
static struct cs_ty *cs_enum_spec (struct node *n, struct cs_spec *spc, int alone);
static struct cs_ty *cs_type_of_specs (struct node *s, struct cs_spec *spc)
{
  int cnt[16], sg = 0, uns = 0, lng = 0, q = 0, isatomic = 0, k = 0, alone = 0;
  long i = 0;
  struct cs_ty *t = 0;
  while (k < 16) cnt[k++] = 0;
  spc->t = 0; spc->sc = SC_NONE; spc->istypedef = 0; spc->inl = 0; spc->noret = 0; spc->algn = 0; spc->mode = 0;
  spc->vec = 0; spc->packed = 0; spc->transparent = 0; spc->thr = 0; spc->defined_rec = 0; spc->autotype = 0; spc->cxxauto = 0; spc->cexpr = 0;
  spc->alnmax = 0; spc->hasaln = 0; spc->weak = 0; spc->ctor = 0; spc->err = 0; spc->ctorprio = -1; spc->pcs = 0; spc->used = 0; spc->ainl = 0;
  spc->avx = T->avx;
  spc->virt = 0; spc->vspec = 0;
  spc->aliasee = 0; spc->ifunc = 0; spc->section = 0; spc->cleanup = 0; spc->asmlabel = 0; spc->linkc = 0; spc->expl = 0;
  alone = T->alone;
  T->alone = 0;
  while (i < s->count) {
    struct node *w = s->kids[i];
    /* (C++, M3 step 3: typename X<T>::y where an instance is read, the type its name names) */
    if (T->cxx && cs_is (w, "typename") && w->count == 1 && cs_is (w->kids[0], "::")) w = w->kids[0];
    if (w->count == 0) {
      unsigned char *p = w->text;
      long n = w->len;
      if (same (p, n, "typedef")) spc->istypedef = 1;
      else if (same (p, n, "extern")) spc->sc = SC_EXTERN;
      else if (same (p, n, "static")) spc->sc = SC_STATIC;
      /* (C++ (Q17): auto is the type found from the value, not C's storage class, whose int it was) */
      else if (same (p, n, "auto") && T->cxx) { spc->autotype = 1; spc->cxxauto = 1; }
      else if (same (p, n, "auto")) spc->sc = SC_AUTO;
      else if (same (p, n, "register")) spc->sc = SC_REGISTER;
      else if (same (p, n, "__thread") || same (p, n, "_Thread_local") || same (p, n, "thread_local")) spc->thr |= 1;
      else if (same (p, n, "inline") || same (p, n, "__inline") || same (p, n, "__inline__")) spc->inl = 1;
      else if (same (p, n, "_Noreturn")) ;
      else if (same (p, n, "const") || same (p, n, "__const") || same (p, n, "__const__")) q |= Q_CONST;
      else if (same (p, n, "volatile") || same (p, n, "__volatile") || same (p, n, "__volatile__")) q |= Q_VOLATILE;
      else if (same (p, n, "restrict") || same (p, n, "__restrict") || same (p, n, "__restrict__")) q |= Q_RESTRICT;
      else if (same (p, n, "_Atomic")) isatomic = 1;
      else if (same (p, n, "__seg_fs")) q |= Q_FS;
      else if (same (p, n, "__seg_gs")) q |= Q_GS;
      else if (same (p, n, "constexpr") && T->cxx) spc->cexpr = 1;
      else if (same (p, n, "__extension__") || same (p, n, "constexpr")) ;
      else if (same (p, n, "extern \"C\"")) spc->linkc = 1;
      else if (same (p, n, "explicit") && T->cxx) spc->expl = 1;
      /* (C++, M2 Q19: virtual; override and final, cparse's marks of what follows a method's parameters) */
      else if (same (p, n, "virtual") && T->cxx) spc->virt = 1;
      else if (same (p, n, "override") && T->cxx) spc->vspec |= 1;
      else if (same (p, n, "final") && T->cxx) spc->vspec |= 2;
      else if (same (p, n, "void")) cnt[6] = 1;
      else if (same (p, n, "char")) cnt[1] = 1;
      else if (same (p, n, "short")) cnt[2] = 1;
      else if (same (p, n, "int")) cnt[3] = 1;
      else if (same (p, n, "long")) lng++;
      else if (same (p, n, "float")) cnt[4] = 1;
      else if (same (p, n, "double")) cnt[5] = 1;
      else if (same (p, n, "signed") || same (p, n, "__signed") || same (p, n, "__signed__")) sg = 1;
      else if (same (p, n, "unsigned")) uns = 1;
      else if (same (p, n, "_Bool") || same (p, n, "bool")) cnt[7] = 1;
      else if (same (p, n, "__int128")) cnt[8] = 1;
      else if (same (p, n, "_Complex") || same (p, n, "__complex") || same (p, n, "__complex__")) cnt[9] = 1;
      else if (same (p, n, "_Float16")) t = cs_basic (TY_FLOAT16);
      else if (same (p, n, "_Float32")) t = cs_basic (TY_FLOAT);
      else if (same (p, n, "_Float64") || same (p, n, "_Float32x")) t = cs_basic (TY_DOUBLE);
      else if (same (p, n, "_Float64x")) t = cs_basic (TY_LDOUBLE);
      else if (same (p, n, "_Float128")) t = cs_basic (T->target == 1 ? TY_FLOAT128 : TY_LDOUBLE);
      else if (same (p, n, "__float128")) t = cs_basic (TY_FLOAT128);
      else if (same (p, n, "__float80")) t = cs_basic (TY_LDOUBLE);
      else if (same (p, n, "__ibm128")) t = cs_basic (TY_IBM128);
      else if (same (p, n, "__fp16")) t = cs_basic (TY_HALF);
      else if (same (p, n, "__bf16")) t = cs_basic (TY_BF16);
      else if (same (p, n, "_Fract")) cnt[10] = 1;
      else if (same (p, n, "_Accum")) cnt[11] = 1;
      else if (same (p, n, "_Sat")) cnt[12] = 1;
      else if (same (p, n, "__auto_type")) spc->autotype = 1;
      /* (C++'s wchar_t, char16_t, char32_t: the target's wchar_t, unsigned short, unsigned int; not yet types of their own) */
      else if (T->cxx && same (p, n, "wchar_t")) t = cs_basic (T->wchar_k);
      else if (T->cxx && same (p, n, "char16_t")) t = cs_basic (TY_USHORT);
      else if (T->cxx && same (p, n, "char32_t")) t = cs_basic (TY_UINT);
      else {
        struct cs_decl *d = cs_nlook (p, n, 0);
        struct cs_ty *sugt;
        if (!d || d->k != DK_TYPEDEF) cs_fail ("an unknown type name", w);
        sugt = cs_ty_new (TY_TYPEDEF);
        sugt->name = d->name;
        sugt->nlen = d->nlen;
        sugt->to = d->t;
        sugt->algn = d->algn;
        t = sugt;
      }
    } else if (cs_is (w, "struct") || cs_is (w, "union") || (T->cxx && cs_is (w, "class"))) { t = cs_rec_spec (w, spc, alone); }
    /* (C++, M3 step 3: a class template's instance, Box<int>, ns::Box<int>) */
    else if (T->cxx && (cs_is (w, "<>") || (cs_is (w, "::") && w->count && cs_is (w->kids[w->count - 1], "<>")))) t = cx_inst_of (w);
    else if (T->cxx && cs_is (w, "::")) {
      /* (C++, Q9: a type by its qualified name, a typedef's or a class's) */
      struct cs_bind *b = cs_qlook_b (w, 0);
      struct cs_decl *d = b ? b->v : 0;
      if (d && d->k == DK_TYPEDEF) {
        struct cs_ty *sugt = cs_ty_new (TY_TYPEDEF);
        sugt->name = d->name;
        sugt->nlen = d->nlen;
        sugt->to = d->t;
        sugt->algn = d->algn;
        t = sugt;
      } else {
        b = cs_qlook_b (w, 1);
        if (!b) cs_fail ("an unknown type name", w);
        t = cs_rec_ty (b->v);
      }
    }
    else if (T->cxx && cs_is (w, "decltype")) {
      /* (C++: decltype (e): a name's or a member's declared type, a value's type; an lvalue's, a reference, not yet) */
      struct cs_ex *e = cs_ex_of (w->kids[0]);
      struct node *k = w->kids[0];
      if (e->lv && !(k->count == 0 || cs_is (k, "::") || cs_is (k, ".") || cs_is (k, "->"))) cs_fail ("not yet: decltype of an lvalue that is no name (a reference)", w);
      t = e->t;
      if (e->k == E_REF && e->d && e->d->k == DK_FUNC && e->d->builtin) t = e->d->t;
    }
    else if (cs_is (w, "enum")) t = cs_enum_spec (w, spc, alone);
    else if (cs_is (w, "__attribute__")) cs_attrs (w, spc);
    else if (cs_is (w, "[[]]")) ;
    else if (cs_is (w, "typeof") || cs_is (w, "__typeof") || cs_is (w, "__typeof__") || cs_is (w, "typeof_unqual") || cs_is (w, "__typeof_unqual__")) {
      struct node *kid = w->kids[0];
      struct cs_ty *x, *sugt;
      if (cs_is (kid, "type") && kid->count) x = cs_type_of_name (kid);
      else { struct cs_ex *e = cs_ex_of (kid); x = e->t; if (e->k == E_REF && e->d && e->d->k == DK_FUNC && e->d->builtin) x = e->d->t; }
      if (w->text[w->len - 1] == 'l' || w->text[w->len - 3] == 'q') x = cs_unqual (x);
      sugt = cs_ty_new (TY_TYPEOF);
      sugt->to = x;
      t = sugt;
    }
    else if (cs_is (w, "_Alignas") || cs_is (w, "alignas")) {
      struct node *kid = w->kids[0];
      if (cs_is (kid, "type") && kid->count) spc->algn = cs_ty_align (cs_type_of_name (kid));
      else { long long v = 0; T->cexok++; cs_eval (cs_ex_of (kid), &v); T->cexok--; spc->algn = v; }
      {
        /* (T3c: as c2ff.pl reads a type's from the text: nothing but spaces before its parenthesis, none in it; else the largest) */
        long long v = spc->algn;
        if (cs_is (kid, "type") && kid->count) {
          unsigned char *p = w->text + w->len;
          while (*p == ' ' || *p == '\t' || *p == '\n') p++;
          if (*p != '(') v = T->maxalign;
          else { p++; while (*p && *p != '(' && *p != ')') p++; if (*p != ')') v = T->maxalign; }
        }
        if (!spc->hasaln || v > spc->alnmax) spc->alnmax = v;
      }
      spc->hasaln = 1;
    }
    else if (cs_is (w, "_BitInt")) { long long v = 0; cs_eval (cs_ex_of (w->kids[0]), &v); t = cs_ty_new (uns ? TY_UBITINT : TY_BITINT); t->n = v; }
    else if (cs_is (w, "_Atomic")) { struct cs_ty *x = cs_ty_new (TY_ATOMIC); x->to = cs_type_of_name (w->kids[0]); t = x; }
    i++;
  }
  (void) alone;
  /* (C++, Q17: auto's place, an int underneath until the value's type is found) */
  if (spc->cxxauto) {
    k = 0;
    while (k < 16) { if (cnt[k]) t = T->intt; k++; }
    if (t || sg || uns || lng) cs_fail ("auto with a type", s);
    t = cs_ty_new (TY_INT);
    t->isauto = 1;
  }
  if (!t) t = cs_basic_of (cnt, sg, uns, lng);
  else if (cnt[9] && cs_is_flt (t)) { struct cs_ty *c = cs_ty_new (TY_COMPLEX); c->to = t; t = c; }
  if (isatomic) { struct cs_ty *x = cs_ty_new (TY_ATOMIC); x->to = t; t = x; }
  t = cs_qual (t, q);
  spc->t = t;
  return t;
}
static long cs_ownrecs;   /* C++: the count of classes that are their unit's own, over all units (cs_rec's ownid) */
static struct cs_rec *cs_new_rec (int k, struct node *tag, struct node *where)
{
  struct cs_rec *r = alloc (sizeof (struct cs_rec));
  struct cs_buf b;
  r->k = k;
  r->nsp = T->nsp;
  r->unnamed = T->unnamed > 0;
  if (T->cxx && (r->unnamed || T->fn)) r->ownid = ++cs_ownrecs;
  if (tag) { r->tag = tag->text; r->tlen = tag->len; }
  else {
    cs_b_init (&b);
    cs_b_str (&b, "(anon at ");
    cs_place (&b, where->text);
    cs_b_byte (&b, ')');
    r->loc = b.p;
    r->llen = b.n;
  }
  return r;
}
static struct cs_ty *cs_rec_ty (struct cs_rec *r) { struct cs_ty *t = cs_ty_new (r->k); t->rec = r; return t; }
static void cs_member_decl (struct node *m, struct cs_rec *r);
/* (T3c) a record's or enum's definition: in the unit's list, its record's or function's, or the unit's declarations */
static void cs_top_add (int k, struct cs_decl *d, struct cs_rec *r, struct node *src, int ext)
{
  struct cs_top *t = alloc (sizeof (struct cs_top));
  t->k = k;
  t->d = d;
  t->r = r;
  t->src = src;
  t->specs = T->cur_specs;
  if (ext) { if (T->extlast) T->extlast->nxt = t; else T->ext1 = t; T->extlast = t; }
  else { if (T->toplast) T->toplast->nxt = t; else T->top1 = t; T->toplast = t; }
}
static void cs_inner_add (struct cs_rec *r, struct cs_rec *in, struct cs_field *f)
{
  struct cs_inner *i = alloc (sizeof (struct cs_inner));
  i->r = in;
  i->f = f;
  if (r->in_last) r->in_last->nxt = i; else r->in_first = i;
  r->in_last = i;
}
static void cs_note_rec (struct cs_rec *r)
{
  if (T->allreclast) T->allreclast->allnext = r; else T->allrec1 = r;
  T->allreclast = r;
  if (T->currec && !r->inlisted) { r->inlisted = 1; cs_inner_add (T->currec, r, 0); }
  if (T->fn) {
    struct cs_decl *f = T->fn;
    r->infn = f;
    if (f->ntags == f->roomtags) {
      long m = f->roomtags * 2 + 8, i = 0;
      struct cs_rec **a = alloc (m * sizeof (struct cs_rec *));
      while (i < f->ntags) { a[i] = f->tags[i]; i++; }
      f->tags = a;
      f->roomtags = m;
    }
    f->tags[f->ntags] = r;
    f->ntags = f->ntags + 1;
  } else if (!T->currec && !T->exdepth && !T->builtins && T->keep) cs_top_add (r->k == TY_ENUM ? TOP_ENUM : TOP_REC, 0, r, 0, 0);
}
/* C++ (M2 Q18): the class a base clause names (struct Square : Shape): a class's name, a typedef's of a class, qualified too */
static struct cs_rec *cx_names_rec (struct node *w)
{
  struct cs_bind *b;
  struct cs_decl *d;
  struct cs_rec *r = 0;
  /* (M3 step 3: a class template's instance, struct D : Base<int, D>) */
  if (T->cxx && (cs_is (w, "<>") || (cs_is (w, "::") && w->count && cs_is (w->kids[w->count - 1], "<>")))) return cx_inst_of (w)->rec;
  if (cs_is (w, "::") && w->count) {
    b = cs_qlook_b (w, 0); d = b ? b->v : 0;
    if (d && d->k == DK_TYPEDEF) { struct cs_ty *c = cs_canon (d->t); if (c->k == TY_STRUCT || c->k == TY_UNION) r = c->rec; }
    else { b = cs_qlook_b (w, 1); if (b) r = b->v; }
  } else {
    b = cs_nlook_b (w->text, w->len, 0); d = b ? b->v : 0;
    if (d && d->k == DK_TYPEDEF) { struct cs_ty *c = cs_canon (d->t); if (c->k == TY_STRUCT || c->k == TY_UNION) r = c->rec; }
    if (!r) { b = cs_nlook_b (w->text, w->len, 1); if (b) r = b->v; }
  }
  return r;
}
/* (M2 Q21) every base class of r, its bases' too, into all (*na of them; at most 64, more stops at w) */
static void cs_d_bases (struct cs_rec *r, struct cs_rec **all, int *na, struct node *w)
{
  int k;
  for (k = 0; k < r->nbase; k++) {
    if (*na == 64) cs_fail ("not yet: more than 64 base class subobjects", w);
    all[(*na)++] = r->bases[k];
    cs_d_bases (r->bases[k], all, na, w);
  }
}
/* (Q22, batch 3) r's virtual bases (r->vb): each base's in Itanium's inheritance graph order (a virtual base before its
   own virtual bases), each once; a nearly empty one stops (Itanium may share its vptr as a primary base: not yet) */
static void cs_vb_add (struct cs_rec *r, struct cs_rec *v, struct node *w)
{
  int i;
  for (i = 0; i < r->nvb; i++) if (r->vb[i] == v) return;
  if (r->nvb == 32) cs_fail ("not yet: more than 32 virtual base classes", w);
  cs_layout (v);
  /* (ttpc reads a virtual base's offset in the vtable by its vptr's field: one without is not yet) */
  if (!v->dyn) cs_fail ("not yet: a virtual base class without virtual functions (Q22, batch 3)", w);
  if (v->dyn && v->nvsize == T->pbytes * 8) cs_fail ("not yet: a nearly empty virtual base class (Itanium may make it a primary base)", w);
  /* (Q22 (c): the vcall offsets are in the virtual base's one vtable group; one with a second group, a dynamic base after
     its primary one, at any depth of that chain, is not yet) */
  {
    struct cs_rec *c = v;
    while (c) {
      struct cs_rec *pr = 0;
      int j, nd = 0;
      for (j = 0; j < c->nbase; j++) if (c->bases[j]->dyn) { nd++; if (!pr) pr = c->bases[j]; }
      if (nd > 1) cs_fail ("not yet: a virtual base class with a second dynamic base (Q22 (c): the vcall offsets of its parts)", w);
      c = pr;
    }
  }
  r->vb[r->nvb++] = v;
}
static void cs_vb_of (struct cs_rec *r, struct node *w)
{
  int k, i;
  r->nvb = 0;
  for (k = 0; k < r->nbase; k++) {
    struct cs_rec *b = r->bases[k];
    /* (Q22 (b): a base with virtual bases of its own is built by its constructor's base variant, its vptrs from the VTT; not
       yet: one that is virtual (a VTT for it in the class's), one whose own base has virtual bases (a VTT in its VTT); stops,
       not code right only for an object of the base's class itself. One that overrides a function of its virtual base is
       (c): its slot in the virtual base's group is a virtual thunk, through the vcall offset) */
    if (b->nvb && r->bvirt[k]) cs_fail ("not yet: a virtual base class with virtual bases of its own (Q22 (b): its VTT in the class's)", w);
    if (b->nvb) {
      int j;
      for (j = 0; j < b->nbase; j++)
        if (!b->bvirt[j] && b->bases[j]->nvb) cs_fail ("not yet: a base class whose own base has virtual bases (Q22 (b): a VTT in its VTT)", w);
    }
    if (r->bvirt[k]) cs_vb_add (r, b, w);
    for (i = 0; i < b->nvb; i++) cs_vb_add (r, b->vb[i], w);
  }
}
static struct cs_rec *cx_base_rec (struct node *w)
{
  struct cs_rec *r = cx_names_rec (w);
  if (!r || r->k == TY_ENUM) cs_fail ("a base class's name that names no class (g++: expected class-name)", w);
  if (r->k == TY_UNION) cs_fail ("a union as a base class (g++: derived union invalid)", w);
  if (!r->complete) cs_fail ("a base class not yet defined (g++: invalid use of incomplete type)", w);
  return r;
}
/* whether a class is POD for layout (Itanium's, as g++ has it: scratch/q18/pod.cc): no constructor, destructor or copy
   assignment of its own (one = default is none), no field that is not public, no base class */
static int cx_layout_pod (struct cs_rec *r)
{
  long i = 0;
  if (r->base || r->nonpub || r->dyn) return 0;
  while (i < r->nmeth) {
    struct cs_decl *m = r->meth[i++];
    if (m->mimpl) continue;
    if (m->mkind == 2 || m->mkind == 3) return 0;
    if (cs_eqb (m->name, m->nlen, (unsigned char *) "operator=", 9)) return 0;
  }
  return 1;
}
static struct cs_ty *cs_rec_spec (struct node *n, struct cs_spec *spc, int alone)
{
  int k = cs_is (n, "union") ? TY_UNION : TY_STRUCT;
  struct node *tag = 0, *body = 0, *basen = 0, *finaln = 0, *basens[16];
  int nbasen = 0;
  struct cs_rec *r = 0;
  struct cs_spec ratt;
  long i = 0;
  ratt.algn = 0; ratt.packed = 0; ratt.transparent = 0; ratt.noret = 0; ratt.mode = 0; ratt.vec = 0; ratt.thr = 0;
  ratt.alnmax = 0; ratt.hasaln = 0; ratt.weak = 0; ratt.ctor = 0; ratt.err = 0; ratt.aliasee = 0; ratt.ifunc = 0; ratt.section = 0; ratt.cleanup = 0; ratt.asmlabel = 0; ratt.used = 0;
  while (i < n->count) {
    struct node *w = n->kids[i];
    if (cs_is (w, "{")) body = w;
    else if (T->cxx && cs_is (w, "base") && w->count >= 1 && w->count <= 3) {
      /* (M2 Q21: several bases, a node for each, in their order) */
      if (nbasen == 16) cs_fail ("not yet: more than 16 base classes", w);
      if (!basen) basen = w;
      basens[nbasen++] = w;
    }
    else if (T->cxx && cs_is (w, "final class")) finaln = w;
    else if (cs_is (w, "__attribute__")) cs_attrs (w, &ratt);
    else if (w->count == 0 && !cs_is (w, "[[]]")) tag = w;
    else if (T->cxx && cs_is (w, "::") && w->count) tag = w;
    i++;
  }
  /* (C++, M3 step 3: a class template's definition read as its instance, by the instance's name) */
  if (T->cxx && T->inst_spec == n) { tag = T->inst_tag; T->inst_spec = 0; }
  if (tag && T->cxx && cs_is (tag, "::") && tag->count) {
    /* (C++, Q16: struct List::Iter { ... }, a nested class defined outside its class (or named by its full name): the
       class its class declares) */
    struct cs_nsp *qs;
    struct cs_rec *cr;
    struct node *nm = tag->kids[tag->count - 1];
    struct cs_bind *b;
    long l;
    unsigned char *f;
    cs_qual_split (tag, &qs, &cr);
    if (cr) { f = cs_clscat (cr, nm->text, nm->len, &l); b = cs_lookup_b (f, l, 1); }
    else b = cs_lookup_in (qs, nm->text, nm->len, 1);
    if (!b || !b->v || ((struct cs_rec *) b->v)->k != k) cs_fail ("a class named by a qualified name that its class or namespace does not declare", tag);
    r = b->v;
    if (body && cr && T->currec) cs_fail ("not yet: a nested class defined outside its class inside another class", tag);
    if (body && T->fn) cs_fail ("not yet: a class defined by its qualified name in a function", tag);
  } else if (tag) {
    struct cs_bind *b;
    /* (C++, Q9: a class of a namespace is named by its full name, io::Buf; Q16: of a class, by its class's, List::Node) */
    struct node *ft = cs_ns_tag (tag);
    if (body || alone) { b = cs_lookup_b (ft->text, ft->len, 1); if (b && b->level == T->level) r = b->v; }
    else { b = cs_nlook_b (tag->text, tag->len, 1); if (b) r = b->v; }
    if (!r) {
      r = cs_new_rec (k, ft, n);
      cs_bind (ft->text, ft->len, 1, r);
      cs_ns_also (tag->text, tag->len, 1, r);
      if (T->cxx && T->currec && T->currec->tag) cx_nested (r, n);
    }
  } else r = cs_new_rec (k, 0, n);
  if (body) {
    /* (C++: a class defined twice in one scope is g++'s error) */
    if (T->cxx && r->complete) cs_fail ("redefinition of a class", n);
    if (T->dump && !(T->exdepth && T->fn && !T->inenum)) { cs_o_kind ("record"); cs_o_f (cs_pick (k == TY_STRUCT, "struct", "union")); cs_o_name (r->tag, r->tlen); cs_o_str ("\n"); }
    cs_note_rec (r);
    r->dtext = n->text;
    r->dlen = T->src + c_off_of (n) - 1 - n->text;
    /* (C++, Q15: its members public, a class's private, until a label) */
    if (T->cxx) cx_acc_begin (r, n);
    if (finaln) r->final = 1;
    /* (C++, M2 Q18: its base class, its field first: no name, isbase; M2 Q21: each base's, in their order) */
    {
      int bk = 0;
      if (nbasen) r->first = r->last = 0;
      while (bk < nbasen) {
        struct node *bn = basens[bk];
        struct cs_rec *scb = T->cls, *br;
        /* (M3 step 3: an instance's base named by its parameters, template <class T> struct Der : Box<T>: they are its
           member types) */
        if (r->isinst) T->cls = r;
        br = cx_base_rec (bn->kids[bn->count - 1]);
        T->cls = scb;
        struct cs_field *f = alloc (sizeof (struct cs_field));
        int j = 0;
        if (br == r) cs_fail ("a class as its own base (g++: invalid use of incomplete type)", bn);
        /* (M2 Q20: no class derives from a final one) */
        if (br->final) cs_fail ("a class derived from a final class (g++: cannot derive from 'final' base)", bn);
        while (j < bk) { if (r->bases[j] == br) cs_fail ("a class named twice as a base (g++: duplicate base type)", bn); j++; }
        f->t = cs_rec_ty (br);
        f->width = -1;
        f->isbase = 1;
        f->bwhole = cx_layout_pod (br);
        if (r->last) r->last->nxt = f; else r->first = f;
        r->last = f;
        r->bases[bk] = br;
        r->bfld[bk] = f;
        /* (M2 Q24 (a): a private or protected base, cparse's leaf first; Q22 (batch 3): virtual before it) */
        r->bvirt[bk] = bn->count >= 2 && cs_is (bn->kids[0], "virtual");
        r->baccs[bk] = bn->count == 2 + r->bvirt[bk] ? (cs_is (bn->kids[r->bvirt[bk]], "private") ? 2 : 1) : 0;
        if (r->bvirt[bk]) f->bwhole = 0;
        r->nbase = ++bk;
      }
      if (nbasen) {
        struct cs_rec *br;
        /* (M2 Q19: a dynamic base's vptr is the class's, its slots the first of the class's; M2 Q21: the primary base's;
           M2 Q22a (a): the primary one is the first dynamic base, laid out at 0 wherever the source names it) */
        /* (Q22, batch 3: a virtual base is never the primary one here: a nearly empty one that Itanium would take stops,
           cs_vb_of) */
        r->pk = 0;
        while (r->pk < nbasen && !(r->bases[r->pk]->dyn && !r->bvirt[r->pk])) r->pk++;
        if (r->pk == nbasen) r->pk = 0;
        br = r->bases[r->pk];
        r->base = br;
        r->bwhole = r->bfld[r->pk]->bwhole;
        r->bacc = r->baccs[r->pk];
        r->dyn = br->dyn;
        r->nvirt = br->nvirt;
        if (r->bvirt[r->pk]) { r->dyn = 0; r->nvirt = 0; }
        bk = 0;
        while (bk < nbasen) {
          if (r->bases[bk]->dyn) r->dyn = 1;
          bk++;
        }
        /* (Q22, batch 3: its virtual bases, a class with one dynamic: a vptr for their offsets) */
        cs_vb_of (r, basens[0]);
        if (r->nvb) r->dyn = 1;
        /* (M2 Q21: each base class once among all the subobjects; one twice is Q22's: not yet, but where every path to
           it is virtual: one subobject) */
        if (nbasen > 1 || r->nvb) {
          struct cs_rec *all[64];
          int na = 0, i;
          cs_d_bases (r, all, &na, basens[0]);
          for (i = 0; i < na; i++)
            if (cx_base_count (r, all[i]) > 1) cs_fail ("not yet: a class that holds a base class twice (Q22)", basens[nbasen > 1]);
        }
      }
    }
    {
      struct cs_rec *outer = T->currec, *scls = T->cls;
      /* (Q16: a nested class defined outside its class: its body in its class's scope, as inside it) */
      if (T->cxx && r->outer && !outer) T->cls = 0;
      T->currec = r;
      i = 0;
      while (i < body->count) { cs_member_decl (body->kids[i], r); i++; }
      T->currec = outer;
      T->cls = scls;
    }
    r->complete = 1;
    if (T->cxx) cx_class_done (r);
    r->alnmax = ratt.alnmax;
    r->hasaln = ratt.hasaln;
    if (ratt.algn) r->algn = ratt.algn;
    if (ratt.packed) r->packed = 1;
    if (ratt.transparent) r->transparent = 1;
    if (!tag) spc->defined_rec = 1;
    cs_layout_and_dump (r);
  } else {
    if (ratt.algn && !r->complete) r->algn = ratt.algn;
    /* (an attribute after a tag without a body is the declaration's) */
    if (ratt.weak) spc->weak = 1;
  }
  return cs_rec_ty (r);
}
static void cs_layout_and_dump (struct cs_rec *r)
{
  /* laid out at the end, when a typedef may have named it */
  if (T->nrecs == T->roomrecs) {
    long m = T->roomrecs * 2 + 64, i = 0;
    struct cs_rec **a = alloc (m * sizeof (struct cs_rec *));
    while (i < T->nrecs) { a[i] = T->recs[i]; i++; }
    T->recs = a;
    T->roomrecs = m;
  }
  if (T->dump) T->recs[T->nrecs++] = r;
}
static void cs_tmpl_names (struct node *n);
static void cs_member_decl (struct node *m, struct cs_rec *r)
{
  struct cs_spec spc;
  long i = 1;
  if (cs_is (m, "__extension__")) { cs_member_decl (m->kids[0], r); return; }
  /* (M3 step 2: a member template, a specialization of one, left out: step 3 makes their instances) */
  if (T->cxx && cs_is (m, "template")) {
    /* (a constructor template, template <typename T> A (T x): not yet; it was left out, A a (3.5) C's items) */
    if (m->count == 2 && (cs_is (m->kids[1], "ctor") || cs_is (m->kids[1], "dtor"))) cs_fail ("not yet: a constructor template (template <typename T> S (T))", m);
    cs_tmpl_names (m);
    return;
  }
  if (T->cxx && (cx_acc_item (m, r) || cx_member_type (m, r) || cx_static_member (m, r) || cx_using_member (m, r) || cx_member (m, r))) return;
  if (cs_is (m, "_Static_assert") || cs_is (m, "directive") || cs_is (m, ";")) {
    if (cs_is (m, "_Static_assert")) { struct cs_ex *c = cs_rv (cs_ex_of (m->kids[0])); int k = cs_scalar_kind (&c, cs_basic (TY_BOOL)); c = cs_ice (c, cs_basic (TY_BOOL), k); if (T->dump && !(T->exdepth && T->fn && !T->inenum)) { cs_o_kind ("static_assert"); cs_o_str ("\n"); cs_dump_in (c); } { struct cs_ex *msg = 0; if (m->count > 1) msg = cs_ex_of (m->kids[1]); cx_static_assert (c, msg, m); } }
    return;
  }
  if (!cs_is (m, "decl")) cs_fail ("a member csema does not know", m);
  cs_type_of_specs (m->kids[0], &spc);
  if (m->count == 1) {
    /* an anonymous struct or union member */
    struct cs_field *f;
    /* (C++: a class, struct, union or enum with a name, or an enum, declared alone in a class declares a type and
       no member, as g++ has it (the class's size without it): not C's anonymous member) */
    if (T->cxx && spc.t && (spc.t->k == TY_ENUM || ((spc.t->k == TY_STRUCT || spc.t->k == TY_UNION) && spc.t->rec && spc.t->rec->tag))) return;
    f = alloc (sizeof (struct cs_field));
    f->t = spc.t;
    f->width = -1;
    f->anon = 1;
    f->acc = r->acc;
    if (r->acc) r->nonpub = 1;
    if (r->last) r->last->nxt = f; else r->first = f;
    r->last = f;
    cs_inner_add (r, 0, f);
    return;
  }
  while (i < m->count) {
    struct node *id = m->kids[i];
    struct cs_dinfo dinf;
    struct cs_spec fa;
    struct cs_field *f = alloc (sizeof (struct cs_field));
    struct cs_ex *w = 0;
    long j = 1;
    dinf.name = 0; dinf.nlen = 0; dinf.ps = 0; dinf.np = 0; dinf.fn = 0; dinf.kr = 0;
    fa = spc;
    fa.algn = 0; fa.packed = 0;
    while (j < id->count) { if (cs_is (id->kids[j], "__attribute__")) cs_attrs (id->kids[j], &fa); j++; }
    if (spc.algn) fa.algn = spc.algn;
    if (spc.packed) fa.packed = 1;
    f->t = cs_declarator (id->kids[0], spc.t, &dinf, &fa);
    if (fa.mode) f->t = cs_mode_type (f->t, fa.mode);
    if (fa.vec) { struct cs_ty *v = cs_ty_new (TY_VECTOR); v->to = f->t; v->n = fa.vec; f->t = v; }
    f->name = dinf.name;
    f->nlen = dinf.nlen;
    f->width = -1;
    /* (C++, M2 Q20: no field of an abstract class) */
    if (T->cxx) {
      struct cs_buf fb;
      cs_b_init (&fb);
      if (r->tag) { cs_b_bytes (&fb, r->tag, r->tlen); cs_b_str (&fb, "::"); }
      if (dinf.name) cs_b_bytes (&fb, dinf.name, dinf.nlen);
      cx_abs_check (f->t, 1, fb.p, fb.n, id);
    }
    /* (C++, Q15: its access; one not public, no aggregate) */
    f->acc = r->acc;
    if (r->acc) r->nonpub = 1;
    f->algn = fa.algn;
    f->packed = fa.packed;
    f->alnmax = fa.alnmax;
    f->hasaln = fa.hasaln;
    j = 1;
    while (j < id->count) {
      if (cs_is (id->kids[j], ":")) {
        long long v = 0;
        int ok;
        w = cs_constant (cs_lval_conv (cs_ex_of (id->kids[j]->kids[0])));
        T->cexok++;
        ok = cs_eval (w, &v);
        T->cexok--;
        if (T->cxx && !ok && cx_ce_hascall (w)) cs_fail ("a bit-field's width that is no constant (or not yet one csema works out)", id);
        f->width = v;
      }
      /* (C++: a default member initializer, read in each constructor that does not init the field) */
      if (cs_is (id->kids[j], "=") && T->cxx) f->dmi = id->kids[j]->kids[0];
      j++;
    }
    if (r->last) r->last->nxt = f; else r->first = f;
    r->last = f;
    cs_inner_add (r, 0, f);
    if (T->dump && !(T->exdepth && T->fn && !T->inenum)) { cs_o_kind ("field"); cs_o_name (f->name, f->nlen); cs_o_ty (f->t); if (f->width >= 0) cs_o_f ("bits"); cs_o_str ("\n"); if (w) cs_dump_in (w); }
    i++;
  }
}
static struct cs_ty *cs_enum_spec (struct node *n, struct cs_spec *spc, int alone)
{
  struct node *tag = 0, *body = 0, *ut = 0, *ft = 0;
  struct cs_rec *r = 0;
  struct cs_ty *fixed = 0;
  long i = 0;
  int scoped = 0;
  while (i < n->count) {
    struct node *w = n->kids[i];
    if (cs_is (w, "{")) body = w;
    /* (enum E : short, C23's and C++'s underlying type, Q14's 3a) */
    else if (cs_is (w, ":") && w->count) ut = w;
    /* (C++: enum class, cparse's leaf class first, Q14) */
    else if (T->cxx && i == 0 && w->count == 0 && cs_is (w, "class")) scoped = 1;
    else if (w->count == 0) tag = w;
    i++;
  }
  if (ut) {
    struct cs_spec us;
    fixed = cs_unqual (cs_canon (cs_type_of_specs (ut->kids[0], &us)));
    if (!cs_is_int (fixed) || fixed->k == TY_ENUM || fixed->k == TY_BITINT || fixed->k == TY_UBITINT) cs_fail ("an enum's underlying type that is no integer type", ut);
  }
  if (!body && (ut || scoped)) cs_fail ("not yet: an enum declared without its constants (opaque)", n);
  /* (an attribute after a tag without a body is the declaration's) */
  if (!body) {
    i = 0;
    while (i < n->count) { if (cs_is (n->kids[i], "__attribute__")) cs_attrs (n->kids[i], spc); i++; }
  }
  if (tag) {
    struct cs_bind *b;
    ft = cs_ns_tag (tag);
    if (body || alone) { b = cs_lookup_b (ft->text, ft->len, 1); if (b && b->level == T->level) r = b->v; }
    else { b = cs_nlook_b (tag->text, tag->len, 1); if (b) r = b->v; }
    if (!r) {
      r = cs_new_rec (TY_ENUM, ft, n);
      cs_bind (ft->text, ft->len, 1, r);
      cs_ns_also (tag->text, tag->len, 1, r);
      if (T->cxx && T->currec && T->currec->tag) cx_nested (r, n);
    }
  } else r = cs_new_rec (TY_ENUM, 0, n);
  if (!tag && T->cxx && T->currec && T->currec->tag && body) cs_fail ("not yet: an enum without a name inside a class (question 16)", n);
  if (body) {
    long ne = body->count, j = 0;
    struct cs_decl **enums = alloc ((ne + 1) * sizeof (struct cs_decl *));
    struct cs_ex **inits = alloc ((ne + 1) * sizeof (struct cs_ex *));
    struct cs_decl *last = 0;
    long long negbits = 0, posbits = 0;
    int allint;
    struct cs_ty *best, *promo;
    long smark = 0;
    if (T->dump && !(T->exdepth && T->fn && !T->inenum)) { cs_o_kind ("enum"); cs_o_name (r->tag, r->tlen); cs_o_str ("\n"); }
    cs_note_rec (r);
    r->enums = enums;
    r->nenums = ne;
    r->scoped = scoped;
    r->fixed = fixed;
    /* (a scoped enum's constants are seen bare only inside it, by its later constants' values) */
    if (scoped) smark = cs_scope_in ();
    while (j < ne) {
      struct node *en = body->kids[j];
      struct node *nm = en->kids[0];
      struct cs_decl *d = alloc (sizeof (struct cs_decl));
      long a = 1;
      d->k = DK_ENUMC;
      d->name = nm->text;
      d->nlen = nm->len;
      /* (C++, Q9: an enumerator of a namespace's enum is named by its full name, io::red) */
      if (T->cxx && T->level == 0 && !T->currec && !scoped) d->name = cs_ns_decl (nm->text, nm->len, &d->nlen);
      /* (Q14's 1b: a scoped enum's constant is named by its enum, Color::red, geo::Axis::y: its key and every use's name;
         Q16's 2: a class's unscoped enum's too, List::Kind::big) */
      if (scoped || r->outer) {
        unsigned char *b = alloc (ft->len + nm->len + 3);
        long q = 0;
        while (q < ft->len) { b[q] = ft->text[q]; q++; }
        b[q++] = ':'; b[q++] = ':';
        while (q < ft->len + 2 + nm->len) { b[q] = nm->text[q - ft->len - 2]; q++; }
        b[q] = 0;
        d->name = b;
        d->nlen = q;
      }
      inits[j] = 0;
      while (a < en->count) {
        if (cs_is (en->kids[a], "=")) {
          struct cs_ex *x;
          /* (a record an enumerator's value defines is the enum's, dumped there) */
          T->inenum++;
          x = cs_constant (cs_lval_conv (cs_ex_of (en->kids[a]->kids[0])));
          T->inenum--;
          long long v = 0;
          int ok;
          T->cexok++;
          ok = cs_eval (x->kid[0], &v);
          T->cexok--;
          if (T->cxx && !ok && cx_ce_hascall (x)) cs_fail ("an enum's value that is no constant (or not yet one csema works out)", nm);
          v = cs_wrap (v, x->t);
          if (fixed) {
            /* (a value its underlying type has, as g++ and C23 want) */
            if (cs_wrap (v, fixed) != v || (v < 0 && !cs_is_signed (fixed) && !(cs_is_int (x->t) && !cs_is_signed (x->t)))) cs_fail ("an enum's constant whose value its underlying type has not", nm);
            if (!cs_same_ty (x->t, fixed)) x = cs_ice (x, fixed, CK_INTEGRALCAST);
            d->t = fixed;
          } else if (v >= -2147483647LL - 1 && v <= 2147483647LL) {
            if (cs_kind (x->t) != TY_INT) x = cs_ice (x, T->intt, CK_INTEGRALCAST);
            d->t = T->intt;
          } else d->t = cs_unqual (x->t);
          d->val = v;
          d->hasinit = 1;
          d->uns = cs_is_int (x->t) && !cs_is_signed (x->t);
          /* (C++, Q17: a value of a constexpr function's call, worked out: the number) */
          if (T->cxx && cx_ce_hascall (x)) x = cx_ce_lit (v, d->t);
          inits[j] = x;
        }
        a++;
      }
      if (!inits[j] && fixed) {
        d->t = fixed;
        d->val = last ? last->val + 1 : 0;
        if (last && cs_wrap (d->val, fixed) != d->val) cs_fail ("an enum's constant whose value its underlying type has not", nm);
      } else if (!inits[j]) {
        if (!last) { d->t = T->intt; d->val = 0; }
        else {
          d->t = last->t;
          d->val = last->val + 1;
          if (cs_kind (d->t) == TY_INT && d->val > 2147483647LL) d->t = cs_basic (TY_UINT);
          else if (cs_kind (d->t) == TY_UINT && d->val > 4294967295LL) d->t = cs_basic (TY_LONG);
        }
      }
      if (fixed) d->uns = !cs_is_signed (fixed);
      if (scoped) cs_bind (nm->text, nm->len, 0, d);
      else if (r->outer) {
        /* (Q16: an unscoped enum's constant is its class's name too, List::big) */
        long l;
        unsigned char *f = cs_clscat (r->outer, nm->text, nm->len, &l);
        cs_bind (f, l, 0, d);
      }
      else cs_bind (d->name, d->nlen, 0, d);
      if (T->cxx && T->level == 0 && !T->currec && !scoped) cs_ns_also (nm->text, nm->len, 0, d);
      enums[j] = d;
      last = d;
      j++;
    }
    j = 0;
    while (j < ne) {
      long long v = enums[j]->val;
      int signedv = cs_is_signed (enums[j]->t);
      if (signedv && v < 0) { long long b = 1; while (b < 64 && !(v >= -((long long) 1 << (b - 1)))) b++; if (b > negbits) negbits = b; }
      else { long long b = 0; unsigned long long u = (unsigned long long) v; while (u) { b++; u >>= 1; } if (b > posbits) posbits = b; }
      j++;
    }
    if (negbits) {
      if (negbits <= 32 && posbits < 32) { best = cs_basic (TY_INT); promo = best; }
      else if (negbits <= T->lbytes * 8 && posbits < T->lbytes * 8) { best = cs_basic (TY_LONG); promo = best; }
      else { best = cs_basic (TY_LLONG); promo = best; }
    } else {
      if (posbits <= 32) { best = cs_basic (TY_UINT); promo = best; }
      else if (posbits <= T->lbytes * 8) { best = cs_basic (TY_ULONG); promo = best; }
      else { best = cs_basic (TY_ULLONG); promo = best; }
    }
    if (scoped) cs_scope_out (smark);
    /* (an underlying type written: the enum is that type, its promotion that type's) */
    if (fixed) { best = fixed; promo = cs_ty_size (fixed) < 4 ? cs_basic (TY_INT) : fixed; }
    r->intty = best;
    r->promo = promo;
    r->complete = 1;
    /* (each an int if all fit one; else each the enum's type, as clang and C23: RT_TABLE_UNSPEC of an enum with RT_TABLE_MAX 0xFFFFFFFF) */
    {
      long q = 0;
      allint = 1;
      while (q < ne) { long long w = enums[q]->val; if (w < -2147483647LL - 1 || w > 2147483647LL) allint = 0; q++; }
    }
    j = 0;
    while (j < ne) {
      struct cs_decl *d = enums[j];
      long long v = d->val;
      struct cs_ty *nt;
      if (fixed) nt = fixed;
      else if (allint) nt = T->intt;
      else if (cs_same_ty (d->t, best)) nt = d->t;
      else nt = best;
      if (inits[j] && !cs_same_ty (nt, inits[j]->t)) inits[j] = cs_cast_force (inits[j], nt, CK_INTEGRALCAST);
      d->t = nt;
      d->val = cs_wrap (v, nt);
      if (T->dump && !(T->exdepth && T->fn && !T->inenum)) { cs_o_kind ("enumerator"); cs_o_name (d->name, d->nlen); cs_o_ty (d->t); cs_o_str ("\n"); if (inits[j]) cs_dump_in (inits[j]); }
      j++;
    }
    /* (C++: an enumerator is of its enum's type once the enum is complete, so that an operator on it is the enum's, Q6) */
    /* (and C23's of an enum of an underlying type) */
    if (T->cxx || fixed) { struct cs_ty *et = cs_rec_ty (r); j = 0; while (j < ne) { enums[j]->t = et; j++; } }
    if (!tag) spc->defined_rec = 1;
  }
  return cs_rec_ty (r);
}

/* ---- declarators ---- */
static struct cs_ty *cs_param_type (struct node *p, struct cs_pdecl *pd)
{
  struct cs_spec spc;
  struct cs_dinfo dinf;
  struct cs_ty *t;
  long i = 1;
  cs_type_of_specs (p->kids[0], &spc);
  dinf.name = 0; dinf.nlen = 0; dinf.ps = 0; dinf.np = 0; dinf.fn = 0; dinf.kr = 0;
  t = spc.t;
  struct node *dn = 0;
  while (i < p->count) {
    struct node *k = p->kids[i];
    if (cs_is (k, "__attribute__")) cs_attrs (k, &spc);
    else if (cs_is (k, "default") && k->count == 1) dn = k->kids[0];
    else t = cs_declarator (k, spc.t, &dinf, &spc);
    i++;
  }
  if (spc.mode) t = cs_mode_type (t, spc.mode);
  {
    struct cs_ty *c = cs_canon (t);
    if (c->k == TY_ARRAY) { struct cs_ty *q = cs_ptr_to (c->to); q->q = c->pq; t = q; }
    else if (c->k == TY_FUNC) t = cs_ptr_to (t);
  }
  pd->name = dinf.name;
  pd->nlen = dinf.nlen;
  pd->t = t;
  /* (C++'s default argument (Q12): read here, where the function is declared, so its names are the declaration's;
     a call that leaves the argument out gets a copy, cx_dflt_fill) */
  pd->dx = dn ? cx_dflt_read (dn, t) : 0;
  return t;
}
static struct cs_ty *cs_declarator0 (struct node *d, struct cs_ty *t, struct cs_dinfo *dinf, struct cs_spec *spc);
/* (Q9: the declarator of io::put (Buf b): its parameters' names looked up in io, its name's namespace (a class's, io::Buf::f:
   its class's)) */
static struct cs_ty *cs_declarator (struct node *d, struct cs_ty *t, struct cs_dinfo *dinf, struct cs_spec *spc)
{
  struct node *q = d;
  struct cs_nsp *sns = T->nsp;
  if (!T->cxx || !T->nsp) return cs_declarator0 (d, t, dinf, spc);
  while (q->count && !cs_is (q, "::")) q = q->kids[0];
  if (cs_is (q, "::") && q->count >= 2) {
    struct cs_nsp *ns;
    struct cs_rec *r;
    cs_qual_split (q, &ns, &r);
    if (r && r->nsp) T->nsp = r->nsp;
    else if (!r && ns) T->nsp = ns;
  }
  t = cs_declarator0 (d, t, dinf, spc);
  T->nsp = sns;
  return t;
}
static struct cs_ty *cs_declarator0 (struct node *d, struct cs_ty *t, struct cs_dinfo *dinf, struct cs_spec *spc)
{
  for (;;) {
    /* C++: S::name (T->dqual the class's name), a method's const (T->dconst) */
    /* (Q9: io::put, a namespace's member: T->dns that namespace) */
    if (cs_is (d, "::") && d->count >= 2) {
      struct cs_nsp *ns;
      struct cs_rec *r;
      cs_qual_split (d, &ns, &r);
      if (!r) T->dns = ns;
      T->dqual = d->kids[0];
      d = d->kids[d->count - 1];
      continue;
    }
    if (d->count == 0) {
      if (!cs_is (d, "?")) { dinf->name = d->text; dinf->nlen = d->len; dinf->where = d; }
      return t;
    }
    if (cs_is (d, "*")) {
      struct cs_ty *p = cs_ptr_to (t);
      long i = 1;
      int at = 0;
      if (cs_canon (t)->ref) cs_fail ("a pointer to a reference", d);
      while (i < d->count) {
        struct node *k = d->kids[i];
        if (cs_is (k, "const") || cs_is (k, "__const") || cs_is (k, "__const__")) p->q |= Q_CONST;
        else if (cs_is (k, "volatile") || cs_is (k, "__volatile") || cs_is (k, "__volatile__")) p->q |= Q_VOLATILE;
        else if (cs_is (k, "restrict") || cs_is (k, "__restrict") || cs_is (k, "__restrict__")) p->q |= Q_RESTRICT;
        else if (cs_is (k, "__seg_fs")) p->q |= Q_FS;
        else if (cs_is (k, "__seg_gs")) p->q |= Q_GS;
        else if (cs_is (k, "_Atomic")) at = 1;
        i++;
      }
      t = p;
      if (at) { struct cs_ty *x = cs_ty_new (TY_ATOMIC); x->to = t; t = x; }
      d = d->kids[0];
      continue;
    }
    /* C++: a reference, T & or T && (question 4): an address underneath, a TY_PTR with its ref */
    if ((cs_is (d, "&") || cs_is (d, "&&")) && d->count == 1) {
      struct cs_ty *p = cs_ptr_to (t);
      int k = cs_kind (t);
      if (k == TY_PTR && cs_canon (t)->ref) cs_fail ("not yet: a reference to a reference", d);
      if (k == TY_VOID) cs_fail ("a reference to void", d);
      if (k == TY_FUNC || k == TY_ARRAY) cs_fail ("not yet: a reference to a function or an array", d);
      p->ref = cs_is (d, "&") ? 1 : 2;
      t = p;
      d = d->kids[0];
      continue;
    }
    if (cs_is (d, "[]")) {
      long i = 1;
      struct node *bytes = 0;
      struct cs_ex *countx = 0;
      long long n = -1;
      int pq = 0;
      while (i < d->count) {
        struct node *k = d->kids[i];
        if (k->count == 0 && (cs_is (k, "const") || cs_is (k, "__const") || cs_is (k, "__const__"))) pq |= Q_CONST;
        else if (k->count == 0 && (cs_is (k, "volatile") || cs_is (k, "__volatile") || cs_is (k, "__volatile__"))) pq |= Q_VOLATILE;
        else if (k->count == 0 && (cs_is (k, "restrict") || cs_is (k, "__restrict") || cs_is (k, "__restrict__"))) pq |= Q_RESTRICT;
        else if (k->count == 0 && cs_is (k, "static")) ;
        else if (cs_is (k, "__attribute__")) ;
        else bytes = k;
        i++;
      }
      if (bytes) {
        if (cs_is (bytes, "*") && bytes->count == 0) n = -2;
        else {
          long long v = 0;
          T->exdepth++;
          countx = cs_ex_of (bytes);
          T->incount = 1;
          T->cexok++;
          if (cs_eval (countx, &v)) n = v; else n = -2;
          /* (a constant size below 0, int a[-3], Ring<short, -3>'s items[N]: an error, as gcc's) */
          if (n == v && v < 0) cs_fail ("an array's size below 0", bytes);
          T->cexok--;
          T->incount = 0;
          T->exdepth--;
        }
      }
      if (cs_canon (t)->ref) cs_fail ("an array of references", d);
      t = cs_array_of (t, n);
      t->pq = pq;
      if (n == -2) { t->count = bytes; t->countx = countx; }
      d = d->kids[0];
      continue;
    }
    if (cs_is (d, "()") || cs_is (d, "() const")) {
      struct cs_ty *f = cs_ty_new (TY_FUNC);
      if (cs_is (d, "() const")) T->dconst = 1;
      struct node *in = d->kids[0];
      long i = 1, np = 0;
      struct cs_pdecl *ps = alloc ((d->count + 1) * sizeof (struct cs_pdecl));
      long mark;
      int kr = 0;
      f->to = t;
      f->proto = 1;
      mark = cs_scope_in ();
      while (i < d->count) {
        struct node *k = d->kids[i];
        if (cs_is (k, "...") && k->count == 0) f->var = 1;
        else if (cs_is (k, "param")) {
          cs_param_type (k, &ps[np]);
          if (ps[np].name) {
            /* in the prototype's scope for the parameters after it (char a[n], __typeof (main)) */
            struct cs_decl *pd = alloc (sizeof (struct cs_decl));
            pd->k = DK_PARAM; pd->name = ps[np].name; pd->nlen = ps[np].nlen; pd->t = ps[np].t;
            cs_bind (pd->name, pd->nlen, 0, pd);
          }
          np++;
        }
        else if (k->count == 0) { ps[np].name = k->text; ps[np].nlen = k->len; ps[np].t = T->intt; np++; kr = 1; }
        i++;
      }
      cs_scope_out (mark);
      /* (C++'s trailing return type, auto f (int v) -> int: the result's type, after auto (Q17)) */
      if (T->cxx && d->count > 1 && cs_is (d->kids[d->count - 1], "->") && d->kids[d->count - 1]->count == 1) {
        if (!t->isauto) cs_fail ("a trailing return type after a type that is not auto", d);
        f->to = cs_type_of_name (d->kids[d->count - 1]->kids[0]);
      }
      if (np == 1 && !kr && !ps[0].name && cs_is_void (ps[0].t) && !cs_quals (ps[0].t) && cs_canon (ps[0].t)->k == TY_VOID) np = 0;
      if (kr || (d->count == 1)) f->proto = 0;
      if (!kr) {
        f->ps = alloc ((np + 1) * sizeof (struct cs_ty *));
        f->np = np;
        i = 0;
        while (i < np) { f->ps[i] = ps[i].t; i++; }
      }
      while (cs_is (in, "( )") && in->count && in->kids[in->count - 1]->count) in = in->kids[in->count - 1];
      if (cs_is (in, "name [[]]")) in = in->kids[0];
      if ((in->count == 0 || (cs_is (in, "::") && in->count >= 2)) && !dinf->fn) { dinf->fn = 1; dinf->ps = ps; dinf->np = np; dinf->kr = kr; }
      t = f;
      d = d->kids[0];
      continue;
    }
    /* (C23's attributes of a name, cparse's name [[]]: the name, its attributes after it, none csema takes) */
    if (cs_is (d, "name [[]]")) { d = d->kids[0]; continue; }
    if (cs_is (d, "( )")) {
      long i = 0;
      while (i < d->count - 1) { if (cs_is (d->kids[i], "__attribute__")) { struct cs_spec a; a.noret = 0; a.mode = 0; a.vec = 0; a.algn = 0; a.packed = 0; a.transparent = 0; a.thr = 0; cs_attrs (d->kids[i], &a); if (a.noret && spc) spc->noret = 1; } i++; }
      d = d->kids[d->count - 1];
      continue;
    }
    cs_fail ("a declarator csema does not know", d);
  }
}
static struct cs_ty *cs_type_of_name (struct node *n)
{
  struct cs_spec spc;
  struct cs_dinfo dinf;
  struct cs_ty *t = cs_type_of_specs (n->kids[0], &spc);
  dinf.name = 0; dinf.nlen = 0; dinf.ps = 0; dinf.np = 0; dinf.fn = 0; dinf.kr = 0;
  if (n->count > 1) t = cs_declarator (n->kids[1], t, &dinf, &spc);
  if (spc.mode) t = cs_mode_type (t, spc.mode);
  if (spc.vec) { struct cs_ty *v = cs_ty_new (TY_VECTOR); v->to = t; v->n = spc.vec; t = v; }
  return t;
}

/* ---- declarations ---- */
static void cs_dump_params (struct cs_dinfo *dinf)
{
  long i = 0;
  if (!T->dump || !dinf->fn) return;
  T->depth++;
  while (i < dinf->np) { cs_o_kind ("param"); cs_o_name (dinf->ps[i].name, dinf->ps[i].nlen); cs_o_ty (dinf->ps[i].t); cs_o_str ("\n"); i++; }
  T->depth--;
}
static struct cs_ty *cs_noreturn_of (struct cs_ty *t)
{
  struct cs_ty *c = cs_canon (t), *r;
  if (c->k != TY_FUNC || c->noret) return t;
  r = cs_ty_copy (c);
  r->noret = 1;
  return r;
}
/* (T3c) what a redeclaration inherits of the attributes before it, as clang's InheritableAttr */
static void cs_sp_inherit (struct cs_spec *sp, struct cs_decl *old)
{
  struct cs_spec *o;
  if (!old || !old->sp) return;
  o = old->sp;
  if (!sp->ctor) { sp->ctor = o->ctor; sp->ctorprio = o->ctorprio; }
  if (!sp->weak) sp->weak = o->weak;
  if (!sp->pcs) sp->pcs = o->pcs;
  if (sp->avx < o->avx) sp->avx = o->avx;
  if (!sp->err) sp->err = o->err;
  if (!sp->section) sp->section = o->section;
  if (!sp->hasaln && o->hasaln) { sp->hasaln = 1; sp->alnmax = o->alnmax; }
}
/* (the declaration a function's declaration redeclares, its attributes inherited; 0 a new function) */
static struct cs_decl *cs_fn_was;
static struct cs_decl *cs_declare_fn (unsigned char *name, long nlen, struct cs_ty *t, int sc, struct cs_spec *spc)
{
  struct cs_decl *old = cs_lookup (name, nlen, 0), *d = alloc (sizeof (struct cs_decl)), *head = 0;
  d->k = DK_FUNC;
  d->name = name;
  d->nlen = nlen;
  d->sc = sc;
  /* (C++: a declaration of the name whose parameters differ from each one's before is an overload, a function of
     its own (Q5): it joins the name's chain (prev); one with the parameters of one in the chain redeclares that) */
  if (T->cxx && old && old->k == DK_FUNC && !old->builtin && cs_canon (t)->proto) {
    struct cs_decl *m = cx_overload_of (old, t);
    if (m != old) { head = old; old = m; }
  }
  /* (C11 6.2.2: a function declared with no storage class, or extern, after a static declaration of it
     has its internal linkage: glibc's as_logd of e_lgamma_r.c and of e_gamma_r.c, each static by its
     prototype, defined as double as_logd (...); taken for one external, lgamma called tgamma's) */
  if (old && old->k == DK_FUNC && old->sc == SC_STATIC && (sc == SC_NONE || sc == SC_EXTERN)) d->sc = SC_STATIC;
  if (spc->noret) t = cs_noreturn_of (t);
  if (old && old->k == DK_FUNC) {
    struct cs_ty *oc = cs_canon (old->t), *nc = cs_canon (t);
    if ((spc->thr & 2) && oc->proto && nc->proto && !cs_compatible (oc, nc)) { d->t = t; d->prev = old; d->builtin = old->builtin; }
    else {
      if (oc->noret && !nc->noret) { t = cs_noreturn_of (t); nc = cs_canon (t); }
      if (!nc->proto && oc->proto) { struct cs_ty *m = cs_ty_copy (oc); m->to = nc->to; m->noret = nc->noret || oc->noret; t = m; }
      d->t = t;
      d->builtin = old->builtin;
      d->prev = old->prev;
      d->hasbody = old->hasbody;
    }
  } else { d->t = t; d->builtin = T->builtins; }
  if (head) d->prev = head;
  cs_fn_was = old && old->k == DK_FUNC ? old : 0;
  cs_bind (name, nlen, 0, d);
  return d;
}
static struct cs_ex *cs_full (struct cs_ex *e) { return e; }
/* (T3c) a block's declaration, for its statement; a function's locals by name */
static void cs_dl_add (struct cs_decl *d, int kind)
{
  struct cs_dl *x = alloc (sizeof (struct cs_dl));
  x->d = d;
  x->kind = kind;
  if (T->dllast) T->dllast->nxt = x; else T->dl1 = x;
  T->dllast = x;
}
static void cs_fn_local (struct cs_decl *d);
static void cs_declare (struct cs_spec *spc, struct node *id, int where)
{
  struct cs_dinfo dinf;
  struct cs_spec da;
  struct cs_ty *t;
  struct node *init = 0, *cargs = 0;
  long j = 1;
  dinf.name = 0; dinf.nlen = 0; dinf.ps = 0; dinf.np = 0; dinf.fn = 0; dinf.kr = 0;
  /* (C++, Q13: int Pool::count = 0;, a static data member's definition: moved into its class) */
  if (T->cxx && where == 0 && !T->dforce && !T->currec && cx_sdat_outside (spc, id)) return;
  da = *spc;
  while (j < id->count) {
    struct node *k = id->kids[j];
    if (cs_is (k, "__attribute__")) cs_attrs (k, &da);
    else if (cs_is (k, "asm")) da.asmlabel = cs_attr_text (k, 0, k->count);
    else if (cs_is (k, "=")) init = k->kids[0];
    else if (cs_is (k, "args")) cargs = k;
    j++;
  }
  T->dns = 0;
  t = cs_declarator (id->kids[0], spc->t, &dinf, &da);
  if (da.mode) t = cs_mode_type (t, da.mode);
  /* (arm's pcs ("aapcs") of a pointer to a function: the function type's) */
  if (da.pcs && cs_canon (t)->k == TY_PTR && cs_canon (cs_canon (t)->to)->k == TY_FUNC) {
    struct cs_ty *f = cs_ty_copy (cs_canon (cs_canon (t)->to));
    f->pcs = 1;
    t = cs_ptr_to (f);
  }
  if (da.vec) { struct cs_ty *v = cs_ty_new (TY_VECTOR); v->to = t; v->n = da.vec; t = v; }
  if (!dinf.name) { T->dns = 0; return; }
  /* (C++, Q9: at a namespace's scope, or named by its namespace (io::put), a declaration's name is its full name; own its
     own) */
  {
    unsigned char *own = dinf.name;
    long on = dinf.nlen;
    if (where == 0) dinf.name = cs_ns_decl (own, on, &dinf.nlen);
    cs_declare1 (spc, id, where, &dinf, &da, t, init, cargs, own, on);
    T->dns = 0;
  }
}
static void cs_declare1 (struct cs_spec *spc, struct node *id, int where, struct cs_dinfo *dp, struct cs_spec *dap, struct cs_ty *t, struct node *init, struct node *cargs, unsigned char *own, long on)
{
  struct cs_dinfo dinf = *dp;
  struct cs_spec da = *dap;
  if (spc->istypedef) {
    struct cs_decl *d = alloc (sizeof (struct cs_decl));
    struct cs_ty *c = cs_canon (t);
    d->k = DK_TYPEDEF;
    d->name = dinf.name;
    d->nlen = dinf.nlen;
    d->t = t;
    d->algn = da.algn;
    if (T->builtins && dinf.nlen > 4 && same (dinf.name, 4, "__SV")) {
      /* aarch64's sizeless SVE types, builtin names of their own */
      d->t = cs_ty_new (TY_SVE);
      d->t->name = dinf.name;
      d->t->nlen = dinf.nlen;
    }
    if ((da.transparent || spc->transparent) && c->k == TY_UNION) c->rec->transparent = 1;
    if (spc->defined_rec && da.hasaln && (c->k == TY_STRUCT || c->k == TY_UNION) && da.alnmax > c->rec->tdalign) c->rec->tdalign = da.alnmax;
    d->sp = alloc (sizeof (struct cs_spec));
    *d->sp = da;
    if (where == 0) cs_top_add (TOP_TYPEDEF, d, 0, id, 0);
    else cs_dl_add (d, 2);
    if (spc->defined_rec && (c->k == TY_STRUCT || c->k == TY_UNION || c->k == TY_ENUM) && !c->rec->tag && !c->rec->td && t == spc->t && !t->q) {
      c->rec->td = dinf.name;
      c->rec->tdlen = dinf.nlen;
    }
    cs_bind (dinf.name, dinf.nlen, 0, d);
    if (where == 0) cs_ns_also (own, on, 0, d);
    cs_o_decl ("typedef", dinf.name, dinf.nlen, t, 0);
    return;
  }
  /* (C++, Q9: a function or a variable of an unnamed namespace is the unit's own, C's static) */
  if (T->cxx && T->unnamed && where == 0 && spc->sc == SC_NONE) spc->sc = SC_STATIC;
  /* (C++: a function declared in a block is its namespace's, io::f; its name in the block its own) */
  if (T->cxx && where != 0 && cs_canon (t)->k == TY_FUNC && !da.linkc && T->nsp && T->nsp->full) dinf.name = cs_nscat (T->nsp, own, on, &dinf.nlen);
  if (cs_canon (t)->k == TY_FUNC) {
    struct cs_decl *d = cs_declare_fn (dinf.name, dinf.nlen, t, spc->sc, &da), *was = cs_fn_was;
    if (dinf.name != own) {
      /* (C's linkage: its own name, c_put, bound as its full name too, net::c_put) */
      if (where == 0 && da.linkc) { d->name = own; d->nlen = on; }
      if (where == 0) cs_ns_also (own, on, 0, d);
      else cs_bind (own, on, 0, d);
    }
    d->sp = alloc (sizeof (struct cs_spec));
    *d->sp = da;
    if (was) cs_sp_inherit (d->sp, was);
    if (T->cxx) cx_fn_named (d, was, id);
    if (T->cxx) cx_fn_defdel (d, id);
    if (spc->cexpr || (was && was->cexpr)) d->cexpr = 1;
    if (T->cxx && cs_canon (cs_canon (d->t)->to)->isauto) cs_fail ("not yet: a declaration of a function whose result is auto, apart from its definition (Q17)", id);
    d->ps = dinf.ps;
    d->np = dinf.np;
    if (T->cxx) cx_dflt_add (d, dinf.ps, dinf.np, was, id);
    d->off = c_off_of (dinf.where);
    if (where == 0) cs_top_add (TOP_FN, d, 0, id, 0);
    else { d->local = 1; cs_dl_add (d, 0); if (spc->sc == SC_EXTERN) cs_top_add (TOP_FN, d, 0, id, 1); cs_fn_local (d); }
    cs_o_decl ("function", dinf.name, dinf.nlen, d->t, spc->sc);
    cs_dump_params (&dinf);
    return;
  }
  {
    struct cs_decl *old = cs_lookup (dinf.name, dinf.nlen, 0), *d = alloc (sizeof (struct cs_decl));
    struct cs_ex *e = 0, *auto0 = 0;
    d->k = DK_VAR;
    d->name = dinf.name;
    d->nlen = dinf.nlen;
    d->sc = spc->sc;
    d->algn = da.algn;
    if (old && old->k == DK_VAR && (where == 0 || spc->sc == SC_EXTERN) && cs_compatible (old->t, t)) t = cs_composite (t, old->t);
    d->t = t;
    d->sp = alloc (sizeof (struct cs_spec));
    *d->sp = da;
    if (old && old->k == DK_VAR && (where == 0 || spc->sc == SC_EXTERN)) cs_sp_inherit (d->sp, old);
    d->off = c_off_of (dinf.where);
    d->tls = spc->thr & 1;
    /* (C++, Q17: auto (its type found from the value, cx_auto_var), constexpr (const, its value a constant csema works out)) */
    if (spc->cxxauto) { cx_auto_check (spc, t, where, init, cargs, id); d->cxauto = 1; }
    if (spc->cexpr) { d->cexpr = 1; t = cs_qual (t, Q_CONST); d->t = t; if (!init && spc->sc != SC_EXTERN && !cargs) cs_fail ("a constexpr variable without its value", id); }
    if (where == 0) cs_top_add (TOP_VAR, d, 0, id, 0);
    else { d->local = 1; cs_dl_add (d, 0); if (spc->sc == SC_EXTERN) cs_top_add (TOP_VAR, d, 0, id, 1); cs_fn_local (d); }
    cs_bind (dinf.name, dinf.nlen, 0, d);
    if (where == 0 && dinf.name != own) { if (da.linkc) { d->name = own; d->nlen = on; } cs_ns_also (own, on, 0, d); }
    /* (C++, Q17's follow-ups: auto's type from the value, read once (cx_auto_pre), before what builds the value) */
    if (spc->cxxauto) { t = cx_auto_decl (d, t, &init, &cargs, id); d->t = t; }
    /* (C++: a variable of a class with a constructor or destructor runs its constructor, F f (3), G g, F h = 4;
       T x (v) of another type is T x = v) */
    if (T->cxx) {
      struct cs_ty *e = cs_canon (t);
      while (e->k == TY_ARRAY) e = cs_canon (e->to);
      if (e != cs_canon (t) && cx_class_with (e, 0)) cs_fail ("not yet: an array of a class with a constructor or destructor", id);
    }
    /* (C++, Q17's follow-ups: a constexpr object of a class with a constructor, built while csema compiles: its fields) */
    if (T->cxx && d->cexpr && cx_class_with (t, 0)) { e = cx_cexpr_ctor (d, init, cargs, id); init = 0; cargs = 0; }
    else if (T->cxx && cx_class_with (t, 0)) {
      e = cx_decl_ctor (d, init, cargs, id, where);
      init = 0;
      cargs = 0;
      if (spc->cxxauto && d->ctor) cs_fail ("not yet: auto of a class whose object a constructor's call apart builds (a copy, a conversion: a question for the user)", id);
    }
    auto0 = cx_auto_pre;
    cx_auto_pre = 0;
    if (cargs) {
      if (cargs->count != 1) cs_fail ("not yet: T x (args) of a type that is no class with a constructor", id);
      init = cargs->kids[0];
    }
    {
      long mark = T->out.n, k = 0, nl;
      unsigned char *later = 0;
      if (T->cxx && cx_is_ref (t)) {
        /* (C++: a reference is bound where it is declared, r: / int / & reference / n / & address) */
        if (spc->autotype && !spc->cxxauto) cs_fail ("not yet: __auto_type & or __auto_type &&", id);
        if (init && (cs_is (init, "{}") || cs_is (init, "{"))) cs_fail ("not yet: a reference bound in braces", id);
        if (init) { struct cs_ex *iv = auto0 ? auto0 : cs_ex_of (init); e = cx_bind (t, iv, init); cx_ref_decl (d, e, where, init); init = 0; }
        else if (spc->sc != SC_EXTERN) cs_fail ("a reference declared without its object", id);
      }
      if (!init && cargs && spc->cxxauto) { if (cargs->count != 1) cs_fail ("not yet: auto x (a, b)", id); init = cargs->kids[0]; }
      if (init) {
        struct cs_ty *done;
        if (spc->cxxauto) e = auto0;
        else if (spc->autotype) { e = cs_rv (cs_ex_of (init)); d->t = cs_unqual (e->t); }
        else { e = cs_init_of (t, init, &done); d->t = done; }
        if (spc->cexpr) e = cx_cexpr_value (d, e, init);
      }
      /* (records and enums an initializer defines come after the declaration, as clang adds them) */
      nl = T->out.n - mark;
      if (nl) { later = alloc (nl); while (k < nl) { later[k] = T->out.p[mark + k]; k++; } T->out.n = mark; }
      d->init = e;
      cs_o_decl ("var", dinf.name, dinf.nlen, d->t, spc->sc);
      if (e) cs_dump_in (cs_full (e));
      if (nl && T->dump) cs_b_bytes (&T->out, later, nl);
    }
  }
}
static void cs_fn_local (struct cs_decl *d) { if (T->cl) cl_local_name (d->name, d->nlen); }
static void cs_decl_item (struct node *n, int where)
{
  struct cs_spec spc;
  long i = 1;
  T->alone = n->count == 1;
  cs_type_of_specs (n->kids[0], &spc);
  T->alone = 0;
  T->cur_specs = n->kids[0];
  while (i < n->count) { cs_declare (&spc, n->kids[i], where); i++; }
}

/* ---- statements ---- */
/* a node's text as a C string */
static char *nd_cstr (struct node *n)
{
  char *c = alloc (n->len + 1);
  long i = 0;
  while (i < n->len) { c[i] = n->text[i]; i++; }
  return c;
}
/* (F-21) the AVX mark of gcc's target options, a list as "avx2,bmi2": 2 for AVX-512 (avx512f ..., avx10.1), 1 for AVX
   (avx, avx2, fma, f16c ...: a 32-byte vector in a ymm register, as -mavx passes it), else 0; ttpc's words avx, avx512 */
static int cs_avx_opt (char *s, long n)
{
  if (n >= 3 && s[0] == 'n' && s[1] == 'o' && s[2] == '-') return 0;
  if (n >= 6 && s[0] == 'a' && s[1] == 'v' && s[2] == 'x' && s[3] == '5' && s[4] == '1' && s[5] == '2') return 2;
  if (n >= 5 && s[0] == 'a' && s[1] == 'v' && s[2] == 'x' && s[3] == '1' && s[4] == '0') return 2;
  if (n >= 3 && s[0] == 'a' && s[1] == 'v' && s[2] == 'x') return 1;
  if (same ((unsigned char *) s, n, "fma") || same ((unsigned char *) s, n, "fma4") || same ((unsigned char *) s, n, "f16c") || same ((unsigned char *) s, n, "xop")) return 1;
  return 0;
}
static int cs_avx_of (char *s)
{
  int m = 0, k;
  long i = 0, j;
  while (s[i]) {
    while (s[i] == ' ' || s[i] == ',') i++;
    j = i;
    while (s[j] && s[j] != ',' && s[j] != ' ') j++;
    k = cs_avx_opt (s + i, j - i);
    if (k > m) m = k;
    i = j;
  }
  return m;
}
static int cs_at (char *s, long i, char *w)
{
  long k = 0;
  while (w[k]) { if (s[i + k] != w[k]) return 0; k++; }
  return 1;
}
/* #pragma GCC target ("..."), push_options, pop_options, reset_options: T->avx, the mark of what follows (gcc's
   intrinsics' headers: push_options, target ("avx"), their functions, pop_options) */
static void cs_pragma_avx (struct node *n)
{
  char *s = nd_cstr (n);
  long i = 0;
  if (s[i] == '#') i++;
  while (s[i] == ' ' || s[i] == '\t') i++;
  if (!cs_at (s, i, "pragma")) return;
  i = i + 6;
  while (s[i] == ' ' || s[i] == '\t') i++;
  if (!cs_at (s, i, "GCC")) return;
  i = i + 3;
  while (s[i] == ' ' || s[i] == '\t') i++;
  if (cs_at (s, i, "push_options")) { if (T->avxsp < 64) T->avxstk[T->avxsp] = T->avx; T->avxsp++; return; }
  if (cs_at (s, i, "pop_options")) { if (T->avxsp > 0) { T->avxsp--; if (T->avxsp < 64) T->avx = T->avxstk[T->avxsp]; } return; }
  if (cs_at (s, i, "reset_options")) { T->avx = 0; return; }
  if (!cs_at (s, i, "target")) return;
  i = i + 6;
  while (s[i]) {
    if (s[i] == '"') {
      long j = i + 1, k = 0;
      char *o;
      int m;
      while (s[j] && s[j] != '"') j++;
      o = alloc (j - i);
      while (k < j - i - 1) { o[k] = s[i + 1 + k]; k++; }
      o[k] = 0;
      m = cs_avx_of (o);
      if (m > T->avx) T->avx = m;
      i = j;
      if (s[i]) i++;
    } else i++;
  }
}
static struct cs_st *cs_st_new (int k, struct node *n)
{
  struct cs_st *s = alloc (sizeof (struct cs_st));
  s->k = k;
  s->src = n;
  s->off = c_off_of (n);
  return s;
}
static void cs_st_add (struct cs_st *b, struct cs_st *k)
{
  if (b->nk == b->room) {
    long m = b->room * 2 + 8, i = 0;
    struct cs_st **a = alloc (m * sizeof (struct cs_st *));
    while (i < b->nk) { a[i] = b->kid[i]; i++; }
    b->kid = a;
    b->room = m;
  }
  b->kid[b->nk] = k;
  b->nk = b->nk + 1;
}
static struct cs_st *cs_stmt (struct node *n);
/* a block's item: a statement, or none (a directive) */
static struct cs_st *cs_item (struct node *n)
{
  if (cs_is (n, "decl")) {
    struct cs_st *s = cs_st_new (S_DECL, n);
    struct cs_dl *saved = T->dl1, *savedl = T->dllast;
    T->dl1 = 0;
    T->dllast = 0;
    cs_decl_item (n, 1);
    s->dl = T->dl1;
    T->dl1 = saved;
    T->dllast = savedl;
    return s;
  }
  if (cs_is (n, "__extension__")) { struct cs_st *s = cs_item (n->kids[0]); if (s) s->off = c_off_of (n); return s; }
  if (cs_is (n, "_Static_assert")) {
    struct cs_ex *c = cs_rv (cs_ex_of (n->kids[0]));
    int k = cs_scalar_kind (&c, cs_basic (TY_BOOL));
    struct cs_st *s = cs_st_new (S_DECL, n);
    c = cs_ice (c, cs_basic (TY_BOOL), k);
    if (T->dump) { cs_o_kind ("static_assert"); cs_o_str ("\n"); cs_dump_in (c); }
    {
      struct cs_dl *d = alloc (sizeof (struct cs_dl));
      d->kind = 1;
      if (n->count > 1) d->msg = cs_ex_of (n->kids[1]);
      s->dl = d;
      /* (Q17's 2a: checked here, in the target's terms, as g++ and gcc do; C++ leaves nothing in the tree) */
      cx_static_assert (c, d->msg, n);
    }
    return s;
  }
  if (cs_is (n, "__label__")) {
    long i = 0;
    while (i < n->count) { cs_label_decl (n->kids[i]->text, n->kids[i]->len); i++; }
    return cs_st_new (S_DECL, n);
  }
  if (cs_is (n, "directive")) { cs_pragma_avx (n->kids[0]); cs_top_add (TOP_WEAK, 0, 0, n->kids[0], 1); return 0; }
  /* (C++, Q9: a block's using-declaration or -directive: nothing in the tree) */
  if (cs_is (n, "using")) { cs_using (n->kids[0]); return cs_st_new (S_DECL, n); }
  if (cs_is (n, "using namespace")) { cs_using_dir (n->kids[0]); return cs_st_new (S_DECL, n); }
  /* (a GNU C nested function, elf's tst-execstack-mod.c's callback in tryme: not yet; cs_stmt
     took it back here for ever, until the stack ran out) */
  if (cs_is (n, "fun def")) cs_fail ("not yet: a nested function", n->count > 1 && n->kids[1]->count ? n->kids[1]->kids[0] : 0);
  return cs_stmt (n);
}
static struct cs_ex *cs_cond_of (struct node *n) { return cs_rv (cx_truth (cs_ex_of (n), n)); }
static int cs_asm_letter (unsigned char c)
{
  /* 1 memory, 2 immediate, 3 a modifier, 0 a register */
  if (c == 'm' || c == 'o' || c == 'V' || c == '<' || c == '>' || c == 'A' || c == 'Q') return 1;
  if (c == 'i' || c == 'n' || c == 'I' || c == 'J' || c == 'K' || c == 'L' || c == 'M' || c == 'N' || c == 'O' || c == 'P' || c == 's' || c == 'E' || c == 'F') return 2;
  if (c == '=' || c == '+' || c == '&' || c == '%' || c == '*' || c == '#' || c == '!' || c == '?' || c == ',' || c == ' ') return 3;
  if (c >= '0' && c <= '9') return 4;
  return 0;
}
static int cs_asm_rv (struct node *s, struct node *outs)
{
  struct cs_buf b;
  long i;
  int reg = 0, mem = 0, imm = 0;
  cs_b_init (&b);
  if (cs_is (s, "str")) { i = 0; while (i < s->count) { cs_tok_bytes (s->kids[i], &b); i++; } } else cs_tok_bytes (s, &b);
  i = 0;
  while (i < b.n) {
    int k = cs_asm_letter (b.p[i]);
    if (b.p[i] == '"') { i++; continue; }
    if (k == 1) mem = 1;
    else if (k == 2) imm = 1;
    else if (k == 4) {
      long m = b.p[i] - '0';
      if (outs && m < outs->count) { struct node *o = outs->kids[m]; return cs_asm_rv (o->kids[o->count - 2], 0); }
      reg = 1;
    }
    else if (k == 0) reg = 1;
    i++;
  }
  if (reg) return 1;
  (void) mem; (void) imm;
  return 0;
}
static struct cs_st *cs_asm_stmt (struct node *n)
{
  long i = 0, sec = 0, nops = 0;
  struct node *outs = 0;
  struct cs_st *s = cs_st_new (S_ASM, n);
  while (i < n->count) { if (cs_is (n->kids[i], ":")) nops = nops + n->kids[i]->count; i++; }
  s->ops = alloc ((nops + 1) * sizeof (struct cs_ex *));
  i = 0;
  while (i < n->count) {
    struct node *k = n->kids[i];
    if (cs_is (k, ":") && k->count >= 0) {
      if (sec < 2) {
        long j = 0;
        if (sec == 0) outs = k;
        while (j < k->count) {
          struct node *o = k->kids[j];
          if (cs_is (o, "operand")) {
            struct cs_ex *e = cs_ex_of (o->kids[o->count - 1]);
            if (sec == 1 && cs_asm_rv (o->kids[o->count - 2], outs)) e = cs_rv (e);
            cs_dump_ex (e);
            s->ops[s->nops] = e;
            s->nops = s->nops + 1;
          }
          j++;
        }
      }
      sec++;
    }
    i++;
  }
  return s;
}
static struct cs_st *cs_stmt1 (struct node *n)
{
  struct cs_st *s;
  if (cs_is (n, "block")) {
    long m = cs_scope_in (), i = 0;
    struct cs_lab *labs = T->labels;
    s = cs_st_new (S_BLOCK, n);
    while (i < n->count) { struct cs_st *k = cs_item (n->kids[i]); if (k) cs_st_add (s, k); i++; }
    T->labels = labs;
    cs_scope_out (m);
    return s;
  }
  if (cs_is (n, "return")) {
    s = cs_st_new (S_RETURN, n);
    if (T->fnauto && !n->count) cx_auto_ret (0, n);
    if (n->count) {
      struct cs_ex *e = cs_ex_of (n->kids[0]);
      if (T->fnauto) e = cx_auto_ret (e, n);
      if (T->fnret && cs_is_void (T->fnret)) { if (!cs_is_void (e->t)) e = cs_ice (cs_rv (e), cs_basic (TY_VOID), CK_TOVOID); }
      else if (T->fnret && T->cxx && cx_is_ref (T->fnret)) e = cx_bind (T->fnret, e, n->kids[0]);
      else if (T->fnret) {
        /* (C++: a return of an object of its class with copy members or a destructor: cx_locals builds it in the result's
           place or writes its copy or move, Q8's 4a) */
        struct cs_ty *rc = cs_canon (T->fnret);
        struct cs_ex *x = e;
        while (x->k == E_PAREN && x->nk) x = x->kid[0];
        if (T->cxx && (rc->k == TY_STRUCT || rc->k == TY_UNION) && rc->rec && (x->lv || x->xv) && cs_is_rec (x->t)
            && cs_canon (x->t)->rec == rc->rec && (!cx_plain_copy (rc->rec) || cx_class_with (T->fnret, 3))) s->objret = 1;
        else {
          /* (a return of a local or a parameter by its name moves it, C++'s: no copy C++ deletes) */
          if (T->cxx && x->k == E_REF && !x->xv && x->d && (x->d->k == DK_PARAM || (x->d->k == DK_VAR && x->d->local && x->d->sc != SC_STATIC && x->d->sc != SC_EXTERN))) {
            struct cs_ex *y = alloc (sizeof (struct cs_ex));
            *y = *x;
            y->lv = 0;
            y->xv = 1;
            e = y;
          }
          e = cs_assign_conv (T->fnret, e);
        }
      }
      cs_dump_ex (e);
      s->e = e;
    }
    return s;
  }
  if (cs_is (n, "break")) return cs_st_new (S_BREAK, n);
  if (cs_is (n, "continue")) return cs_st_new (S_CONTINUE, n);
  if (n->count == 0 || cs_is (n, ";") || cs_is (n, "q")) return cs_st_new (S_NULL, n);
  if (cs_is (n, "expr")) {
    s = cs_st_new (S_EXPR, n);
    s->e = cs_ignored (cs_ex_of (n->kids[0]));
    cs_dump_ex (s->e);
    return s;
  }
  if (cs_is (n, "if constexpr")) return cx_if_constexpr (n);
  if (cs_is (n, "if")) {
    s = cs_st_new (S_IF, n);
    s->e = cs_cond_of (n->kids[0]);
    cs_dump_ex (s->e);
    s->a = cs_stmt (n->kids[1]);
    if (n->count > 2) s->b = cs_stmt (n->kids[2]);
    return s;
  }
  if (cs_is (n, "while")) {
    s = cs_st_new (S_WHILE, n);
    s->e = cs_cond_of (n->kids[0]);
    cs_dump_ex (s->e);
    s->a = cs_stmt (n->kids[1]);
    return s;
  }
  if (cs_is (n, "do")) {
    s = cs_st_new (S_DO, n);
    s->a = cs_stmt (n->kids[0]);
    s->e = cs_cond_of (n->kids[1]);
    cs_dump_ex (s->e);
    return s;
  }
  if (cs_is (n, "for")) {
    long m = cs_scope_in ();
    struct node *a = n->kids[0], *b = n->kids[1], *c = n->kids[2];
    s = cs_st_new (S_FOR, n);
    if (cs_is (a, "expr")) { s->e = cs_ignored (cs_ex_of (a->kids[0])); cs_dump_ex (s->e); }
    else if (!cs_is (a, ";")) s->a = cs_item (a);
    if (cs_is (b, "expr")) { s->e2 = cs_cond_of (b->kids[0]); cs_dump_ex (s->e2); }
    if (cs_is (c, "expr")) { s->e3 = cs_ignored (cs_ex_of (c->kids[0])); cs_dump_ex (s->e3); }
    s->b = cs_stmt (n->kids[3]);
    cs_scope_out (m);
    return s;
  }
  if (cs_is (n, "switch")) {
    struct cs_ex *c0 = cx_int_conv (cs_ex_of (n->kids[0]), n->kids[0]), *c = cs_uuc (c0);
    s = cs_st_new (S_SWITCH, n);
    s->e = c;
    cs_dump_ex (c);
    if (T->nsw < 64) { T->swcond[T->nsw] = c->t; T->swraw[T->nsw] = c0->t; }
    T->nsw++;
    s->a = cs_stmt (n->kids[1]);
    T->nsw--;
    return s;
  }
  if (cs_is (n, "case")) {
    long i = 0;
    struct cs_ty *ct = T->nsw > 0 && T->nsw <= 64 ? T->swcond[T->nsw - 1] : T->intt;
    s = cs_st_new (S_CASE, n);
    while (i < n->count - 1) {
      struct cs_ex *x = cs_constant (cx_ce_fold (cs_ex_of (n->kids[i]), n->kids[i]));
      /* (C++: a case of a switch on a scoped enum is a constant of it, and only such a switch's, Q14) */
      if (T->cxx && T->nsw > 0 && T->nsw <= 64) {
        struct cs_ty *st = T->swraw[T->nsw - 1];
        if ((cx_scoped (st) || cx_scoped (x->t)) && cx_scoped (st) != cx_scoped (x->t)) cx_scoped_fail (n->kids[i]);
      }
      x->isnull = 1;
      x = cs_ice (x, ct, CK_INTEGRALCAST);
      cs_dump_ex (x);
      if (i == 0) s->e = x; else s->e2 = x;
      i++;
    }
    s->a = cs_item (n->kids[n->count - 1]);
    return s;
  }
  if (cs_is (n, "default")) { s = cs_st_new (S_DEFAULT, n); s->a = cs_item (n->kids[0]); return s; }
  if (cs_is (n, "label")) {
    s = cs_st_new (S_LABEL, n);
    s->name = n->kids[0]->text;
    s->nlen = n->kids[0]->len;
    s->lk = cs_label_k (s->name, s->nlen);
    s->a = cs_item (n->kids[n->count - 1]);
    return s;
  }
  if (cs_is (n, "goto *")) {
    s = cs_st_new (S_IGOTO, n);
    s->e = cs_assign_conv (T->cvptr, cs_ex_of (n->kids[0]));
    cs_dump_ex (s->e);
    return s;
  }
  if (cs_is (n, "asm")) return cs_asm_stmt (n);
  if (cs_is (n, "goto")) { s = cs_st_new (S_GOTO, n); s->name = n->kids[0]->text; s->nlen = n->kids[0]->len; s->lk = cs_label_k (s->name, s->nlen); return s; }
  s = cs_item (n);
  return s;
}
/* a statement, in the annotated tree (not -d's lines) a node of its kind over what it holds */
static struct cs_st *cs_stmt (struct node *n)
{
  struct cs_st *s;
  int tr = T->tree && T->dump;
  if (tr) {
    cs_o_kind ((char *) nd_cstr (n));
    if (cs_is (n, "label") || cs_is (n, "goto")) cs_o_name (n->kids[0]->text, n->kids[0]->len);
    cs_o_str ("\n");
    T->depth++;
  }
  s = cs_stmt1 (n);
  if (tr) T->depth--;
  return s;
}
/* (the last of a statement expression, its value: under its labels too, INLINE_VSYSCALL's out: sc_ret) */
static struct cs_st *cs_stmtx_last (struct node *it, struct cs_ex **last)
{
  if (cs_is (it, "expr")) {
    struct cs_st *x = cs_st_new (S_EXPR, it);
    *last = cs_ex_of (it->kids[0]);
    *last = cs_lval_conv (cs_fa_conv (*last));
    cs_dump_ex (*last);
    x->e = *last;
    return x;
  }
  if (cs_is (it, "label")) {
    struct cs_st *s = cs_st_new (S_LABEL, it);
    s->name = it->kids[0]->text;
    s->nlen = it->kids[0]->len;
    s->lk = cs_label_k (s->name, s->nlen);
    s->a = cs_stmtx_last (it->kids[it->count - 1], last);
    return s;
  }
  return cs_item (it);
}
static struct cs_ex *cs_stmt_expr (struct node *blk)
{
  long mark = T->out.n, sm = cs_scope_in (), i = 0;
  struct cs_ex *e = cs_mk (E_STMTX, cs_basic (TY_VOID), 0), *last = 0;
  struct cs_lab *labs = T->labels;
  int ed = T->exdepth, dd = T->depth;
  struct cs_st *b = cs_st_new (S_BLOCK, blk);
  T->exdepth = 0;
  T->depth = 0;
  while (i < blk->count) {
    struct node *it = blk->kids[i];
    if (i == blk->count - 1) { struct cs_st *k = cs_stmtx_last (it, &last); if (k) cs_st_add (b, k); }
    else { struct cs_st *k = cs_item (it); if (k) cs_st_add (b, k); }
    i++;
  }
  T->labels = labs;
  cs_scope_out (sm);
  T->exdepth = ed;
  T->depth = dd;
  if (last) e->t = cs_unqual (last->t);
  e->tlen = T->out.n - mark;
  e->text = alloc (e->tlen + 1);
  i = 0;
  while (i < e->tlen) { e->text[i] = T->out.p[mark + i]; i++; }
  T->out.n = mark;
  e->st = b;
  return e;
}
static void cs_fundef (struct node *n)
{
  struct cs_spec spc, da;
  struct cs_dinfo dinf;
  struct cs_ty *t, *f;
  struct cs_decl *d;
  struct node *body = n->kids[n->count - 1];
  long i = 2, m, on;
  unsigned char *own;
  struct cs_nsp *outerns;
  if (T->cxx && cx_outside_def (n)) return;
  cs_type_of_specs (n->kids[0], &spc);
  dinf.name = 0; dinf.nlen = 0; dinf.ps = 0; dinf.np = 0; dinf.fn = 0; dinf.kr = 0;
  da = spc;
  while (i < n->count - 1) {
    if (cs_is (n->kids[i], "__attribute__")) cs_attrs (n->kids[i], &da);
    else if (cs_is (n->kids[i], "asm")) da.asmlabel = cs_attr_text (n->kids[i], 0, n->kids[i]->count);
    i++;
  }
  T->dns = 0;
  t = cs_declarator (n->kids[1], spc.t, &dinf, &da);
  if (dinf.kr) {
    /* K&R: the declarations' types for the names */
    long k = 2;
    while (k < n->count - 1) {
      struct node *dn = n->kids[k];
      if (cs_is (dn, "decl")) {
        struct cs_spec ks;
        long a = 1;
        cs_type_of_specs (dn->kids[0], &ks);
        while (a < dn->count) {
          struct cs_dinfo pi;
          struct cs_ty *pt;
          long q = 0;
          pi.name = 0; pi.nlen = 0; pi.ps = 0; pi.np = 0; pi.fn = 0; pi.kr = 0;
          pt = cs_declarator (dn->kids[a]->kids[0], ks.t, &pi, &ks);
          if (cs_canon (pt)->k == TY_ARRAY) pt = cs_ptr_to (cs_canon (pt)->to);
          else if (cs_canon (pt)->k == TY_FUNC) pt = cs_ptr_to (pt);
          while (q < dinf.np) { if (cs_eqb (dinf.ps[q].name, dinf.ps[q].nlen, pi.name, pi.nlen)) dinf.ps[q].t = pt; q++; }
          a++;
        }
      }
      k++;
    }
  }
  /* (C++, Q9: a function of a namespace, or named by its namespace (io::put): its full name, its body read in that
     namespace; of an unnamed one, the unit's own (static)) */
  own = dinf.name;
  on = dinf.nlen;
  dinf.name = cs_ns_decl (own, on, &dinf.nlen);
  outerns = T->nsp;
  if (T->dns) T->nsp = T->dns;
  if (T->cxx && T->unnamed && spc.sc == SC_NONE) spc.sc = SC_STATIC;
  {
    struct cs_decl *was;
    d = cs_declare_fn (dinf.name, dinf.nlen, t, spc.sc, &da);
    if (dinf.name != own) {
      if (da.linkc) { d->name = own; d->nlen = on; }
      cs_ns_also (own, on, 0, d);
    }
    T->dns = 0;
    was = cs_fn_was;
    d->hasbody = 1;
    d->sp = alloc (sizeof (struct cs_spec));
    *d->sp = da;
    if (was) cs_sp_inherit (d->sp, was);
    if (T->cxx) cx_fn_named (d, was, n->kids[1]);
    if (T->cxx && !T->preludeend && cx_newdel_name (d->name, d->nlen)) d->rtop = 1;
    if (T->cxx) cx_dflt_add (d, dinf.ps, dinf.np, was, n);
  }
  d->inl = spc.inl;
  d->ps = dinf.ps;
  d->np = dinf.np;
  d->off = c_off_of (dinf.where);
  /* (C++, Q17: constexpr, the mark; auto for the result (no trailing type), found from its returns) */
  if (spc.cexpr) d->cexpr = 1;
  if (T->cxx && cs_canon (cs_canon (d->t)->to)->isauto) d->cxauto = 1;
  T->cur_specs = n->kids[0];
  cs_top_add (TOP_FN, d, 0, n, 0);
  cs_o_decl ("function", dinf.name, dinf.nlen, d->t, spc.sc);
  cs_dump_params (&dinf);
  f = cs_canon (d->t);
  m = cs_scope_in ();
  i = 0;
  while (i < dinf.np) {
    struct cs_decl *p = alloc (sizeof (struct cs_decl));
    p->k = DK_PARAM;
    p->name = dinf.ps[i].name;
    p->nlen = dinf.ps[i].nlen;
    p->t = dinf.ps[i].t;
    if (p->name) cs_bind (p->name, p->nlen, 0, p);
    i++;
  }
  T->fn = d;
  T->fnret = cs_unqual (f->to);
  T->fnauto = d->cxauto;
  T->fnded = 0;
  T->depth++;
  T->labels = 0;
  T->labcount = 0;
  {
    struct cs_st *bs = cs_stmt (body);
    /* (an auto result no return gives a value: void) */
    if (T->fnauto && !T->fnded) { f->to = cs_basic (TY_VOID); T->fnret = f->to; }
    T->fnauto = 0;
    d->body = cx_locals (d, bs);
  }
  T->depth--;
  T->fn = 0;
  T->fnret = 0;
  cs_scope_out (m);
  T->nsp = outerns;
}
/* C++ (Q9): a namespace's definition (namespace io { ... }, inline namespace v2 { ... }): its declarations read with it the
   namespace whose scope is read */
static void cs_external (struct node *n);
static void cs_ns_def (struct node *n)
{
  struct cs_nsp *outer = T->nsp, *s;
  struct node *nm = n->kids[0];
  struct cs_bind *b;
  long l, i = 1;
  unsigned char *q = cs_nscat (outer, nm->text, nm->len, &l);
  b = cs_lookup_top (q, l, 3);
  if (b) {
    s = b->v;
    if (!cs_eqb (s->full, s->flen, q, l)) cs_fail ("not yet: a namespace's alias opened as a namespace", nm);
  } else {
    s = alloc (sizeof (struct cs_nsp));
    s->full = q;
    s->flen = l;
    s->up = outer;
    s->inl = cs_is (n, "inline namespace");
    cs_bind (q, l, 3, s);
  }
  T->nsp = s;
  while (i < n->count) { cs_external (n->kids[i]); i++; }
  T->nsp = outer;
}
/* C++ (Q9): using a::x; (q the node :: of its name): what a::x is (a function's, a variable's, a typedef's, a class's) bound
   as x where it is: in a block, or in the namespace whose scope is read (its full name and x, with that name's functions
   one set of overloads); nothing in the tree, a use of x is of a::x */
static void cs_using (struct node *q)
{
  struct cs_nsp *s;
  struct cs_rec *r;
  struct node *nm = q->kids[q->count - 1];
  struct cs_bind *bord, *btag;
  cs_qual_split (q, &s, &r);
  if (r) cs_fail ("not yet: a using-declaration of a class's member (question 16)", q);
  bord = cs_lookup_in (s, nm->text, nm->len, 0);
  btag = cs_lookup_in (s, nm->text, nm->len, 1);
  if (!bord && !btag) cs_fail ("a using-declaration of no declaration", q);
  if (T->level > 0) {
    if (bord) cs_bind (nm->text, nm->len, 0, bord->v);
    if (btag) cs_bind (nm->text, nm->len, 1, btag->v);
    return;
  }
  {
    long l;
    unsigned char *k = cs_nscat (T->nsp, nm->text, nm->len, &l);
    if (bord) { cs_bind_also (k, l, 0, bord->v); cs_ns_also (nm->text, nm->len, 0, bord->v); }
    if (btag) { cs_bind (k, l, 1, btag->v); cs_ns_also (nm->text, nm->len, 1, btag->v); }
  }
}
/* C++ (Q9): using namespace a::b; its names seen where it is (a block, or the namespace whose scope is read and its
   openings), as if declared in the nearest namespace around both (cs_nlook_b); nothing in the tree */
static void cs_using_dir (struct node *nm)
{
  struct cs_nsp *x = cs_ns_named (nm), *a = T->nsp;
  struct cs_udir *u;
  while (a && !cs_ns_within (x, a)) a = a->up;
  if (T->ndirs == T->roomdirs) {
    long m = T->roomdirs * 2 + 8, i = 0;
    struct cs_udir *v = alloc (m * sizeof (struct cs_udir));
    while (i < T->ndirs) { v[i] = T->dirs[i]; i++; }
    T->dirs = v;
    T->roomdirs = m;
  }
  u = &T->dirs[T->ndirs++];
  u->ns = x;
  u->at = a ? a : T->nsglob;
  u->in = T->nsp;
  u->level = T->level;
}
/* C++ (M3 step 2): templates read and kept, none made yet. A class, function, variable or alias template (a
   specialization's too), an explicit instantiation and a deduction guide are left out of the tree: step 3 makes their
   instances. What else cparse reads that csema does not make yet stops csema at its place, outside templates */
static int cs_tmpl_node (struct node *n)
{
  return cs_is (n, "template") || cs_is (n, "template instance") || cs_is (n, "extern") || cs_is (n, "deduction guide");
}
/* (a template's names, kept: a use of one outside templates stops csema, not yet, as cs_unknown says) */
static struct node *cs_dname (struct node *d)
{
  while (d && d->count) d = cs_is (d, "::") ? d->kids[d->count - 1] : d->kids[0];
  return d;
}
static void cs_tmpl_names (struct node *n)
{
  long i;
  if (cs_tmpl_node (n)) { if (n->count && !cs_is (n, "deduction guide")) cs_tmpl_names (n->kids[n->count - 1]); return; }
  if (cs_is (n, "fun def") && n->count > 1) { cs_tname_add (cs_dname (n->kids[1])); return; }
  if (cs_is (n, "using =") && n->count) { cs_tname_add (n->kids[0]); return; }
  if (!cs_is (n, "decl") || !n->count) return;
  for (i = 0; i < n->kids[0]->count; i++) {
    struct node *t = n->kids[0]->kids[i];
    if ((cs_is (t, "struct") || cs_is (t, "class") || cs_is (t, "union")) && t->count && !t->kids[0]->count) cs_tname_add (t->kids[0]);
  }
  for (i = 1; i < n->count; i++) cs_tname_add (cs_dname (n->kids[i]));
}
static void cs_m3_check (struct node *n, int inblock)
{
  long i = 0;
  if (cs_tmpl_node (n)) return;
  if (cs_is (n, "lambda")) cs_notyet ("a lambda", n);
  if (cs_is (n, "try")) cs_notyet ("try and catch", n);
  if (cs_is (n, "throw")) cs_notyet ("a throw expression", n);
  if (cs_is (n, "for range")) cs_notyet ("a range-based for (M3's question 7)", n);
  if (cs_is (n, "[] bind")) cs_notyet ("a structured binding", n);
  if (cs_is (n, "attributed")) cs_notyet ("attributes before a statement", n);
  if (cs_is (n, "using typename")) cs_notyet ("using typename", n);
  if (cs_is (n, "member *")) cs_notyet ("a pointer to member", n);
  if (cs_pre (n, "() ") && (n->text[n->len - 1] == '&' || cs_pre (n, "() volatile") || cs_pre (n, "() const volatile"))) cs_notyet ("a volatile or ref-qualified method", n);
  if (cs_is (n, "param") && n->count && cs_is (n->kids[0], "this")) cs_notyet ("an explicit object parameter (this)", n);
  if (!n->count && cs_pre (n, "operator\"\"")) cs_notyet ("a literal operator", n);
  if ((cs_is (n, "struct") || cs_is (n, "union") || cs_is (n, "class") || cs_is (n, "enum")) && n->count && cs_is (n->kids[0], "::") && n->kids[0]->count == 1) cs_notyet ("a tag of the global namespace by its :: (struct ::tm)", n);
  if (cs_is (n, "using") && n->count && cs_is (n->kids[0], "::") && n->kids[0]->count && n->kids[0]->kids[n->kids[0]->count - 1]->count && cs_is (n->kids[0]->kids[n->kids[0]->count - 1], "operator")) cs_notyet ("using a conversion operator", n);
  if (cs_is (n, "namespace =") && inblock) cs_notyet ("a namespace's alias in a block", n);
  if (n->count && (cs_pre (n, "__is_") || cs_pre (n, "__has_") || cs_pre (n, "__reference_") || cs_pre (n, "__remove_") || cs_pre (n, "__add_") || cs_pre (n, "__decay")
      || cs_pre (n, "__underlying_type") || cs_pre (n, "__make_") || cs_pre (n, "__type_pack_element") || cs_pre (n, "__builtin_is_virtual_base_of"))) cs_notyet ("g++'s builtin trait", n);
  if (cs_is (n, "noexcept") && n->count) cs_notyet ("noexcept (e)", n);
  if (cs_is (n, "typename") && n->count) cs_notyet ("typename outside a template", n);
  if (cs_is (n, "<>")) cs_notyet ("a function template's instance (M3's step 4)", n);
  if ((cs_is (n, "new") || cs_pre (n, "delete")) && n->count && !n->kids[0]->count && cs_is (n->kids[0], "::")) cs_notyet ("::new and ::delete", n);
  if (cs_is (n, "fold") || cs_is (n, "sizeof...") || (cs_is (n, "...") && n->count)) cs_notyet ("a pack", n);
  while (i < n->count) {
    struct node *w = n->kids[i++];
    /* (M3 step 3: a class template's instance as a type, a base or a qualified name's part, Box<int>, ns::Box<int>,
       Box<int>::count: its arguments looked at) */
    if (cs_is (w, "<>") && (cs_is (n, "specs") || cs_is (n, "base") || cs_is (n, "::") || cs_is (n, "typename"))) {
      long j = 1;
      while (j < w->count) cs_m3_check (w->kids[j++], inblock);
      continue;
    }
    cs_m3_check (w, inblock || cs_is (n, "block"));
  }
}
static void cs_external (struct node *n)
{
  if (T->cxx && cs_tmpl_node (n)) { cs_tmpl_names (n); cx_tmpl_note (n); return; }
  if (cs_is (n, "decl")) {
    cs_decl_item (n, 0);
    if (!T->dump && !T->nodump && n->count > 1 && n->kids[1]->count && n->kids[1]->kids[0]->count == 0 && same (n->kids[1]->kids[0]->text, n->kids[1]->kids[0]->len, "__csema_end")) T->dump = 1;
    if (n->count > 1 && n->kids[1]->count && n->kids[1]->kids[0]->count == 0 && same (n->kids[1]->kids[0]->text, n->kids[1]->kids[0]->len, "__csema_end")) T->preludeend = 1;
    if (n->count > 1 && n->kids[1]->count && n->kids[1]->kids[0]->count == 0 && same (n->kids[1]->kids[0]->text, n->kids[1]->kids[0]->len, "__csema_mid")) T->builtins = 0;
    return;
  }
  if (cs_is (n, "fun def")) { cs_fundef (n); return; }
  if (cs_is (n, "ctor") || cs_is (n, "ctor explicit") || cs_is (n, "ctor constexpr") || cs_is (n, "ctor explicit constexpr") || cs_is (n, "dtor")) { cx_outside_structor (n); return; }
  if (cs_is (n, "__extension__")) { cs_external (n->kids[0]); return; }
  if (cs_is (n, "_Static_assert")) { cs_item (n); return; }
  if (cs_is (n, "asm")) { cs_top_add (TOP_ASM, 0, 0, n, 0); return; }
  if (cs_is (n, "directive")) { cs_pragma_avx (n->kids[0]); cs_top_add (TOP_WEAK, 0, 0, n->kids[0], 0); return; }
  /* C++ (Q9): namespaces and using */
  if (cs_is (n, "namespace") || cs_is (n, "inline namespace")) { cs_ns_def (n); return; }
  if (cs_is (n, "unnamed namespace")) {
    long i = 0;
    T->unnamed++;
    while (i < n->count) { cs_external (n->kids[i]); i++; }
    T->unnamed--;
    return;
  }
  if (cs_is (n, "namespace =")) {
    long l;
    unsigned char *q = cs_nscat (T->nsp, n->kids[0]->text, n->kids[0]->len, &l);
    cs_bind (q, l, 3, cs_ns_named (n->kids[1]));
    return;
  }
  if (cs_is (n, "using")) { cs_using (n->kids[0]); return; }
  if (cs_is (n, "using namespace")) { cs_using_dir (n->kids[0]); return; }
}

/* ---- the unit ---- */
/* a leaf of bytes, or past 255 a node "token" of pieces (cparse's) */
static struct node *cs_leaf_of (unsigned char *p, long n)
{
  struct node *r;
  long i = 0;
  if (n <= 255) return nd_text (p, n);
  r = nd ("token");
  while (i < n) { long e = i + 255; if (e > n) e = n; else while (e > i && (p[e] & 0xc0) == 0x80) e--; nd_add (r, nd_text (p + i, e - i)); i = e; }
  return r;
}
void cs_run (struct node *root, unsigned char *src, long n, long skip, int target, int mode, char *name)
{
  long i = 0;
  struct cs_decl *d;
  T = alloc (sizeof (struct cs_cst));
  T->avx = 0;
  T->avxsp = 0;
  T->tab = alloc (65536 * sizeof (struct cs_bind *));
  cs_target_init (target);
  T->src = src;
  T->srcn = n;
  T->skip = skip;
  T->fname = name;
  T->builtins = 1;
  T->tree = mode == 0;
  T->keep = 1;
  T->cxx = c_is_cxx ();
  if (T->cxx) { T->nsglob = alloc (sizeof (struct cs_nsp)); T->nsp = T->nsglob; }
  if (mode == 2) cl_begin ();
  cs_markers ();
  d = alloc (sizeof (struct cs_decl));
  d->k = DK_TYPEDEF;
  d->name = (unsigned char *) "__builtin_va_list";
  d->nlen = 17;
  d->t = T->vptr;
  cs_bind (d->name, d->nlen, 0, d);
  d = alloc (sizeof (struct cs_decl));
  d->k = DK_TYPEDEF; d->name = (unsigned char *) "__int128_t"; d->nlen = 10; d->t = cs_basic (TY_INT128);
  cs_bind (d->name, d->nlen, 0, d);
  d = alloc (sizeof (struct cs_decl));
  d->k = DK_TYPEDEF; d->name = (unsigned char *) "__uint128_t"; d->nlen = 11; d->t = cs_basic (TY_UINT128);
  cs_bind (d->name, d->nlen, 0, d);
  (void) mode;
  /* (M3 step 2: what csema does not make yet, outside templates, stops it before anything) */
  if (T->cxx) cs_m3_check (root, 0);
  while (i < root->count) { cs_external (root->kids[i]); i++; }
  if (T->cxx) cx_inst_finish ();
  i = 0;
  while (i < T->nrecs) { cs_lay_dump (T->recs[i]); i++; }
  if (mode == 2) { cl_run (); return; }
  if (!T->tree) { out_bytes (T->out.p, T->out.n); return; }
  {
    /* the lines as a tree: each line a node of its kind, its fields leaves, the lines one deeper its kids */
    struct node *top = nd (""), *stack[256];
    unsigned char *p = T->out.p;
    long at = 0, nn = T->out.n;
    stack[0] = top;
    while (at < nn) {
      long d = 0, e = at, f;
      struct node *k;
      while (at + 1 < nn && p[at] == ' ' && p[at + 1] == ' ') { d++; at += 2; }
      while (e < nn && p[e] != '\n') e++;
      f = at;
      while (f < e && p[f] != '\t') f++;
      k = nd_text (p + at, f - at);
      while (f < e) {
        long g = f + 1;
        while (g < e && p[g] != '\t') g++;
        nd_add (k, cs_leaf_of (p + f + 1, g - f - 1));
        f = g;
      }
      if (d > 254) d = 254;
      if (d > T->tdepth) d = T->tdepth;
      nd_add (stack[d], k);
      stack[d + 1] = k;
      T->tdepth = d + 1;
      at = e + 1;
    }
    nd_layer (top);
    cp_write_ff (top);
  }
}
