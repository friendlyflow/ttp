/* Copyright (C) 2026 Nico Verrijdt
   This file is part of ttp. It is free software: you can redistribute it
   and/or modify it under the terms of the GNU General Public License as
   published by the Free Software Foundation, version 3 of the License.
   It comes with no warranty. See the file LICENSE for the full text.  */

/* cs_x.c (in cs.c): building expressions from cparse's tree */
static struct cs_ex *cs_constant (struct cs_ex *x);
static struct cs_ex *cs_ex_of (struct node *n);
static struct cs_ty *cs_type_of_name (struct node *n);
static struct cs_ty *cs_type_in_ex (struct node *n) { struct cs_ty *t; T->exdepth++; t = cs_type_of_name (n); T->exdepth--; return t; }
static struct cs_ex *cs_stmt_expr (struct node *blk);
struct cs_st;
static struct cs_ex *cs_init_braced (struct cs_ty *t, struct node *list);

static int cs_is_ident (struct node *n)
{
  unsigned char c;
  if (n->count || n->len == 0) return 0;
  c = n->text[0];
  return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_' || c == '$' || c >= 128;
}
/* a literal's bytes: a leaf's, or a long token's pieces */
static void cs_tok_bytes (struct node *n, struct cs_buf *b)
{
  long i = 0;
  if (n->count == 0) { cs_b_bytes (b, n->text, n->len); return; }
  while (i < n->count) { cs_b_bytes (b, n->kids[i]->text, n->kids[i]->len); i++; }
}
static int cs_digitv (unsigned char c)
{
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  return 99;
}
static int cs_fits (unsigned long long v, int k)
{
  long long nbits = cs_basic_size (k) * 8;
  int sg = k == TY_INT || k == TY_LONG || k == TY_LLONG;
  if (nbits >= 64) return sg ? v <= (unsigned long long) 0x7fffffffffffffffLL : 1;
  if (sg) return v < ((unsigned long long) 1 << (nbits - 1));
  return v < ((unsigned long long) 1 << nbits);
}
/* a fixed point literal's bits (clang's GetFixedPointValue): its decimal value times
   2^scale, truncated; a fract's 1 its largest value */
static unsigned long long cs_fix_bits (unsigned char *p, long len, struct cs_ty *t)
{
  unsigned char *dg = alloc (len + 8), *f;
  long nd = 0, i = 0, nint, m = 0, j;
  long long e = 0;
  int pt = 0, scale = cs_fix_scale (t), b = 0;
  unsigned long long ipart = 0, bits = 0, width = cs_ty_size (t) * 8, max;
  while (i < len) {
    unsigned char c = p[i];
    if (c >= '0' && c <= '9') { dg[nd++] = c - '0'; if (pt) e--; i++; continue; }
    if (c == '.') { pt = 1; i++; continue; }
    if (c == '\'') { i++; continue; }
    break;
  }
  if (i < len && (p[i] == 'e' || p[i] == 'E')) {
    long long x = 0;
    int neg = 0;
    i++;
    if (i < len && (p[i] == '+' || p[i] == '-')) { neg = p[i] == '-'; i++; }
    while (i < len && p[i] >= '0' && p[i] <= '9') { x = x * 10 + (p[i] - '0'); i++; }
    if (neg) x = 0 - x;
    e = e + x;
  }
  /* (the value: digits dg times 10^e; its integer digits, then its fraction's) */
  nint = nd + e;
  f = alloc (nd + (nint < 0 ? 0 - nint : 0) + 8);
  j = 0;
  while (j < nint) { ipart = ipart * 10; if (j < nd) ipart = ipart + dg[j]; j++; }
  j = nint;
  while (j < 0) { f[m++] = 0; j++; }
  while (j < nd) { f[m++] = dg[j]; j++; }
  while (b < scale) {
    int carry = 0;
    j = m - 1;
    while (j >= 0) { int x = f[j] * 2 + carry; f[j] = x % 10; carry = x / 10; j--; }
    bits = bits * 2 + carry;
    b++;
  }
  bits = (ipart << scale) | bits;
  max = cs_fix_uns (t) ? ~(unsigned long long) 0 >> (64 - width) : ~(unsigned long long) 0 >> (65 - width);
  if (cs_fix_code (t) % 6 < 3 && bits == max + 1) bits = max;
  return bits;
}
/* its value as clang writes it (APFixedPoint::toString, of a value not negative): the
   integer part, a point, the fraction's digits to its last (one at least) */
static void cs_fix_text (struct cs_buf *b, unsigned long long bits, int scale)
{
  unsigned long long mask = ~(unsigned long long) 0 >> (64 - scale), fr = bits & mask;
  cs_b_ull (b, bits >> scale);
  cs_b_byte (b, '.');
  do {
    fr = fr * 10;
    cs_b_byte (b, '0' + (int) (fr >> scale));
    fr = fr & mask;
  } while (fr != 0);
}
static struct cs_ex *cs_num_lit (struct node *n)
{
  unsigned char *p = n->text;
  long len = n->len, i = 0, e = len;
  int base = 10, isf = 0, u = 0, l = 0, k;
  /* (one past a node's 255 bytes, in pieces: tst-strtod's) */
  if (n->count) { struct cs_buf jb; cs_b_init (&jb); cs_tok_bytes (n, &jb); p = jb.p; len = jb.n; e = len; }
  unsigned long long v = 0;
  struct cs_ex *x;
  if (len > 1 && p[0] == '0' && (p[1] == 'x' || p[1] == 'X')) {
    base = 16;
    i = 2;
    while (i < len) { if (p[i] == '.' || p[i] == 'p' || p[i] == 'P') isf = 1; i++; }
  } else {
    while (i < len) { if (p[i] == '.' || p[i] == 'e' || p[i] == 'E') isf = 1; i++; }
    if (len > 1 && p[0] == '0' && (p[1] == 'b' || p[1] == 'B')) base = 2;
    else if (p[0] == '0') base = 8;
  }
  /* (a fixed point literal: a decimal one with r or k, C's suffix of fixed point, after
     [u][h|l]: never _Sat, its value's bits in val (no integer constant)) */
  if (base != 16 && (p[len - 1] == 'r' || p[len - 1] == 'R' || p[len - 1] == 'k' || p[len - 1] == 'K')) {
    long s = len - 1;
    int acc = p[len - 1] == 'k' || p[len - 1] == 'K', sz = 1, us = 0;
    if (s > 0 && (p[s - 1] == 'h' || p[s - 1] == 'H')) { sz = 0; s--; }
    else if (s > 0 && (p[s - 1] == 'l' || p[s - 1] == 'L')) { sz = 2; s--; }
    if (s > 0 && (p[s - 1] == 'u' || p[s - 1] == 'U')) { us = 1; s--; }
    x = cs_mk (E_FIX, cs_fix_ty (sz + 3 * acc + 6 * us), 0);
    x->val = (long long) cs_fix_bits (p, s, x->t);
    x->src = n;
    return x;
  }
  /* (an imaginary one, GNU C's 4.0i, I's 1.0iF: the floating literal without its i, of the complex type of it, which
     cl writes as that complex type's value, complex double / 0 / 4 (it was taken as the real number, 3.0 + 4.0i as 7)) */
  {
    long q = 0, w = 0, im = 0;
    while (q < len) { if (p[q] == 'i' || p[q] == 'I' || p[q] == 'j' || p[q] == 'J') im = 1; q++; }
    if (im) {
      struct node *nn = alloc (sizeof (struct node));
      unsigned char *tx = alloc (len + 1);
      struct cs_ex *f;
      struct cs_ty *ct;
      q = 0;
      while (q < len) { if (!(p[q] == 'i' || p[q] == 'I' || p[q] == 'j' || p[q] == 'J')) { tx[w] = p[q]; w++; } q++; }
      nn->count = 0; nn->room = 0; nn->kids = 0; nn->len = w; nn->text = tx;
      f = cs_num_lit (nn);
      if (f->k != E_FLT) cs_fail ("an imaginary literal of an integer", n);
      ct = cs_ty_new (TY_COMPLEX);
      ct->to = cs_canon (f->t);
      f->t = ct;
      return f;
    }
  }
  if (isf) {
    int fk = TY_DOUBLE;
    unsigned char c = p[len - 1];
    if (len > 3 && (same (p + len - 3, 3, "f16") || same (p + len - 3, 3, "F16"))) fk = TY_FLOAT16;
    else if (len > 3 && (same (p + len - 3, 3, "f32") || same (p + len - 3, 3, "F32"))) fk = TY_FLOAT;
    else if (len > 3 && (same (p + len - 3, 3, "f64") || same (p + len - 3, 3, "F64"))) fk = TY_DOUBLE;
    else if (len > 4 && (same (p + len - 4, 4, "f128") || same (p + len - 4, 4, "F128"))) fk = T->target == 1 ? TY_FLOAT128 : TY_LDOUBLE;
    else if (len > 4 && (same (p + len - 4, 4, "f32x") || same (p + len - 4, 4, "F32x"))) fk = TY_DOUBLE;
    else if (len > 4 && (same (p + len - 4, 4, "f64x") || same (p + len - 4, 4, "F64x"))) fk = TY_LDOUBLE;
    else if (c == 'f' || c == 'F') fk = TY_FLOAT;
    else if (c == 'l' || c == 'L') fk = TY_LDOUBLE;
    else if (c == 'q' || c == 'Q') fk = T->target == 1 ? TY_FLOAT128 : TY_LDOUBLE;
    x = cs_mk (E_FLT, cs_basic (fk), 0);
    x->src = n;
    return x;
  }
  i = base == 16 || base == 2 ? 2 : 0;
  while (i < len) {
    int d;
    if (p[i] == '\'') { i++; continue; }
    d = cs_digitv (p[i]);
    if (d >= base) break;
    v = v * base + d;
    i++;
  }
  e = i;
  while (e < len) {
    unsigned char c = p[e];
    if (c == 'u' || c == 'U') u = 1;
    else if (c == 'l' || c == 'L') l++;
    e++;
  }
  if (l == 0 && !u && cs_fits (v, TY_INT)) k = TY_INT;
  else if (l == 0 && (u || base != 10) && cs_fits (v, TY_UINT)) k = TY_UINT;
  else if (l <= 1 && !u && cs_fits (v, TY_LONG)) k = TY_LONG;
  else if (l <= 1 && (u || base != 10) && cs_fits (v, TY_ULONG)) k = TY_ULONG;
  else if (!u && cs_fits (v, TY_LLONG)) k = TY_LLONG;
  else k = TY_ULLONG;
  x = cs_mk (E_INT, cs_basic (k), 0);
  x->val = (long long) v;
  x->isval = 1;
  return x;
}
/* one character of a literal at p (escapes read): its value; *m its length */
static long long cs_lit_char (unsigned char *p, long n, long *m, int *esc)
{
  long i = 1;
  long long v = 0;
  *esc = 1;
  if (p[0] != '\\') {
    /* a UTF-8 sequence */
    unsigned char c = p[0];
    long k = c < 0x80 ? 1 : c < 0xe0 ? 2 : c < 0xf0 ? 3 : 4, j = 1;
    *esc = 0;
    if (k > n) k = 1;
    v = k == 1 ? c : k == 2 ? (c & 0x1f) : k == 3 ? (c & 0x0f) : (c & 0x07);
    while (j < k) { v = (v << 6) | (p[j] & 0x3f); j++; }
    *m = k;
    return v;
  }
  if (n < 2) { *m = 1; return '\\'; }
  if (p[1] >= '0' && p[1] <= '7') {
    while (i < n && i < 4 && p[i] >= '0' && p[i] <= '7') { v = v * 8 + (p[i] - '0'); i++; }
    *m = i;
    return v;
  }
  if (p[1] == 'x') {
    i = 2;
    while (i < n && cs_digitv (p[i]) < 16) { v = v * 16 + cs_digitv (p[i]); i++; }
    *m = i;
    return v;
  }
  if (p[1] == 'u' || p[1] == 'U') {
    long d = p[1] == 'u' ? 4 : 8;
    i = 2;
    while (i < n && i < 2 + d) { v = v * 16 + cs_digitv (p[i]); i++; }
    *m = i;
    *esc = 2;
    return v;
  }
  *m = 2;
  if (p[1] == 'n') return 10;
  if (p[1] == 't') return 9;
  if (p[1] == 'r') return 13;
  if (p[1] == 'a') return 7;
  if (p[1] == 'b') return 8;
  if (p[1] == 'f') return 12;
  if (p[1] == 'v') return 11;
  if (p[1] == 'e' || p[1] == 'E') return 27;
  return p[1];
}
static long cs_utf8_len (long long v) { return v < 0x80 ? 1 : v < 0x800 ? 2 : v < 0x10000 ? 3 : 4; }
/* a literal's prefix: 0 none, 1 u8, 2 L, 3 u, 4 U; *at where its quote is */
static int cs_lit_prefix (unsigned char *p, long *at)
{
  if (p[0] == 'u' && p[1] == '8') { *at = 2; return 1; }
  if (p[0] == 'L') { *at = 1; return 2; }
  if (p[0] == 'u') { *at = 1; return 3; }
  if (p[0] == 'U') { *at = 1; return 4; }
  *at = 0;
  return 0;
}
static struct cs_ty *cs_char_kind_type (int pre)
{
  if (pre == 2) return cs_basic (T->wchar_k);
  if (pre == 3) return cs_basic (TY_USHORT);
  if (pre == 4) return cs_basic (TY_UINT);
  if (pre == 1) return cs_basic (TY_CHAR);
  return cs_basic (TY_CHAR);
}
static struct cs_ex *cs_char_lit (struct node *n)
{
  unsigned char *p = n->text;
  long at, i, end = n->len - 1, count = 0;
  int pre = cs_lit_prefix (p, &at), esc;
  long long v = 0, c;
  struct cs_ex *x;
  i = at + 1;
  while (i < end) {
    long m;
    c = cs_lit_char (p + i, end - i, &m, &esc);
    if (pre == 0 && !esc && m > 1) { long j = 0; while (j < m) { v = (v << 8) | p[i + j]; count++; j++; } i += m; continue; }
    v = pre == 0 ? ((v << 8) | (c & 0xff)) : c;
    count++;
    i += m;
  }
  if (pre == 0) {
    if (count == 1) { v &= 0xff; if (T->char_signed && v >= 128) v -= 256; }
    v = (long long) ((unsigned long long) v & 0xffffffff);
    /* (C++: a one-char literal is a char, sizeof 'a' 1; a multi-char one an int) */
    x = cs_mk (E_CHR, cs_basic (T->cxx && count == 1 ? TY_CHAR : TY_INT), 0);
  } else if (pre == 1) {
    x = cs_mk (E_CHR, cs_basic (TY_UCHAR), 0);
  } else x = cs_mk (E_CHR, cs_char_kind_type (pre), 0);
  x->val = v;
  x->isval = 1;
  return x;
}
/* a string literal (adjacent ones joined): its type, char[N] or the wide one's */
static struct cs_ex *cs_str_lit (struct node *n)
{
  int isstr = n->count && cs_is (n, "str");
  long pi = 0, np = isstr ? n->count : 1;
  long long count = 0;
  int pre = 0;
  struct cs_ex *x;
  while (pi < np) {
    struct node *k = isstr ? n->kids[pi] : n;
    struct cs_buf b;
    long at;
    int pp;
    cs_b_init (&b);
    cs_tok_bytes (k, &b);
    pp = cs_lit_prefix (b.p, &at);
    if (pp > 1) pre = pp;
    pi++;
  }
  pi = 0;
  while (pi < np) {
    struct node *k = isstr ? n->kids[pi] : n;
    struct cs_buf b;
    long at, i, end;
    cs_b_init (&b);
    cs_tok_bytes (k, &b);
    cs_lit_prefix (b.p, &at);
    i = at + 1;
    end = b.n - 1;
    while (i < end) {
      long m;
      int esc;
      long long c = cs_lit_char (b.p + i, end - i, &m, &esc);
      if (pre <= 1) count += esc == 2 ? cs_utf8_len (c) : esc ? 1 : m;
      else if (pre == 3) count += c >= 0x10000 ? 2 : 1;
      else count += 1;
      i += m;
    }
    pi++;
  }
  x = cs_mk (E_STR, cs_array_of (cs_char_kind_type (pre), count + 1), 1);
  x->src = n;
  return x;
}
static struct cs_ex *cs_ref (struct cs_decl *d)
{
  struct cs_ex *e;
  if (d->k == DK_FUNC) e = cs_mk (E_REF, d->builtin ? cs_basic (TY_BUILTINFN) : d->t, 0);
  else if (d->k == DK_ENUMC) { e = cs_mk (E_REF, d->t, 0); e->val = d->val; e->isval = 1; }
  else e = cs_mk (E_REF, d->t, 1);
  e->name = d->name;
  e->nlen = d->nlen;
  e->d = d;
  /* (C++: a name of overloads means one only where it is called, Q5) */
  if (T->cxx && d->k == DK_FUNC && d->prev) e->ovl = cx_has_overloads (d);
  /* (C++: a reference's use is the object it names, r / * pointer) */
  if (T->cxx && (d->k == DK_VAR || d->k == DK_PARAM) && cx_is_ref (d->t)) return cx_deref (e);
  return e;
}
static struct cs_ex *cs_predef (struct node *n)
{
  struct cs_buf b;
  struct cs_ty *t;
  struct cs_ex *e;
  cs_b_init (&b);
  /* (__PRETTY_FUNCTION__ too: gcc's in C is the function's name, as __func__; clang's is its prototype, which
     clangsema.pl's check takes as gcc's: nptl's tst-stack4, assert's message) */
  if (T->fn) cs_b_bytes (&b, T->fn->name, T->fn->nlen);
  t = cs_array_of (cs_qual (cs_basic (TY_CHAR), Q_CONST), b.n + 1);
  e = cs_mk (E_PREDEF, t, 1);
  e->name = n->text;
  e->nlen = n->len;
  cs_add (e, cs_mk (E_STR, t, 1));
  e->text = b.p;
  e->tlen = b.n;
  return e;
}
static struct cs_ex *cs_ident (struct node *n)
{
  struct cs_decl *d;
  if (T->cxx && (T->cls || T->currec)) { struct cs_ex *me = cx_member_named (n); if (me) return me; }
  d = cs_nlook (n->text, n->len, 0);
  if (!d || d->k == DK_TYPEDEF) {
    if (same (n->text, n->len, "__func__") || same (n->text, n->len, "__FUNCTION__") || same (n->text, n->len, "__PRETTY_FUNCTION__")) return cs_predef (n);
    /* (g++'s __null, C++'s NULL: 0 of an integer of a pointer's size, glibc's headers in C++, (char **) __null) */
    if (T->cxx && same (n->text, n->len, "__null")) return cs_num_lit (nd_text ((unsigned char *) cs_pick (T->pbytes == 8, "0L", "0"), T->pbytes == 8 ? 2 : 1));
    /* (C23's, gnu23's libgcc: a literal; nullptr in a typeof) */
    if (same (n->text, n->len, "true") || same (n->text, n->len, "false") || same (n->text, n->len, "nullptr")) {
      struct cs_ex *x = cs_mk (E_TRAIT, n->text[0] == 'n' ? T->vptr : cs_basic (TY_BOOL), 0);
      x->val = n->text[0] == 't';
      x->isval = 1;
      return x;
    }
    cs_fail ("an unknown name", n);
  }
  return cs_ref (d);
}
static struct cs_ex *cs_leaf (struct node *n)
{
  unsigned char c = n->len ? n->text[0] : 0;
  long at;
  if (n->count && cs_is (n, "token") && n->kids[0]->len && ((n->kids[0]->text[0] >= '0' && n->kids[0]->text[0] <= '9') || n->kids[0]->text[0] == '.')) return cs_num_lit (n);
  if (n->count && (cs_is (n, "token") || cs_is (n, "str"))) return cs_str_lit (n);
  if ((c >= '0' && c <= '9') || c == '.') return cs_num_lit (n);
  cs_lit_prefix (n->text, &at);
  if (n->len > at && n->text[at] == '\'') return cs_char_lit (n);
  if (n->len > at && n->text[at] == '"') return cs_str_lit (n);
  return cs_ident (n);
}

/* ---- the builtins' rules ---- */
static int cs_builtin_rule (struct cs_decl *d)
{
  unsigned char *p = d->name;
  long n = d->nlen;
  if (same (p, n, "__builtin_va_start") || same (p, n, "__builtin_va_end") || same (p, n, "__builtin_va_copy")) return BA_NONE;
  if (same (p, n, "__builtin_add_overflow") || same (p, n, "__builtin_sub_overflow") || same (p, n, "__builtin_mul_overflow")) return BA_RVALUE;
  if (same (p, n, "__builtin_constant_p")) return BA_RVALUE;
  if (same (p, n, "__builtin_isless") || same (p, n, "__builtin_islessequal") || same (p, n, "__builtin_isgreater")
      || same (p, n, "__builtin_isgreaterequal") || same (p, n, "__builtin_isunordered") || same (p, n, "__builtin_islessgreater")) return BA_UAC;
  if (same (p, n, "__builtin_isnan") || same (p, n, "__builtin_isinf") || same (p, n, "__builtin_isinf_sign") || same (p, n, "__builtin_isfinite")
      || same (p, n, "__builtin_signbit") || same (p, n, "__builtin_isnormal") || same (p, n, "__builtin_fpclassify") || same (p, n, "__builtin_issignaling")) return BA_FPCLASS;
  return BA_NORMAL;
}
static int cs_builtin_is (struct cs_ex *e, char *name) { return e->k == E_REF && same (e->name, e->nlen, name); }

/* ---- calls ---- */
static int cs_atomic_form (unsigned char *p, long n)
{
  /* 1 Load, 2 LoadCopy, 3 Copy, 4 Arithmetic, 5 Xchg, 6 GNUXchg, 7 GNUCmpXchg; +10 not _n (by address) */
  if (same (p, n, "__atomic_load_n")) return 1;
  if (same (p, n, "__atomic_load")) return 12;
  if (same (p, n, "__atomic_store_n")) return 3;
  if (same (p, n, "__atomic_store")) return 13;
  if (same (p, n, "__atomic_exchange_n")) return 5;
  if (same (p, n, "__atomic_exchange")) return 16;
  if (same (p, n, "__atomic_compare_exchange_n")) return 7;
  if (same (p, n, "__atomic_compare_exchange")) return 17;
  if (n > 13 && same (p, 13, "__atomic_fetc")) return 4;
  if (same (p, n, "__atomic_add_fetch") || same (p, n, "__atomic_sub_fetch") || same (p, n, "__atomic_and_fetch") || same (p, n, "__atomic_or_fetch")
      || same (p, n, "__atomic_xor_fetch") || same (p, n, "__atomic_nand_fetch") || same (p, n, "__atomic_max_fetch") || same (p, n, "__atomic_min_fetch")) return 4;
  return 0;
}
static struct cs_ex *cs_atomic_call (struct node *n, int form)
{
  int byaddr = form > 10, f = form % 10;
  long na = n->count - 1, i, nvals = 1;
  struct cs_ex *a[8], *e;
  struct cs_ty *vt, *byval, *res;
  if (na > 8) na = 8;
  if (f == 1) nvals = 0;
  if (f == 6) nvals = 2;
  if (f == 7) nvals = 3;
  i = 0;
  while (i < na) { a[i] = cs_ex_of (n->kids[i + 1]); i++; }
  a[0] = cs_rv (a[0]);
  vt = cs_unqual (cs_canon (a[0]->t)->to);
  if (cs_kind (vt) == TY_ATOMIC) vt = cs_canon (vt)->to;
  byval = vt;
  if (byaddr) byval = cs_ptr_to (vt);
  res = vt;
  if (f == 2 || f == 3 || f == 6) res = cs_basic (TY_VOID);
  if (f == 7) res = cs_basic (TY_BOOL);
  i = 1;
  while (i < na) {
    struct cs_ty *t;
    if (i <= nvals) {
      if (i == 1) {
        if (f == 4) { t = vt; if (cs_is_ptr (vt)) t = T->ptrdifft; }
        else if (f == 3 || f == 5) t = byval;
        else t = cs_ptr_to (vt);
        if (f == 6) t = byval;
      } else if (i == 2) t = byval;
      else t = cs_basic (TY_BOOL);
    } else t = cs_basic (TY_INT);
    a[i] = cs_assign_conv (t, a[i]);
    i++;
  }
  e = cs_mk (E_ATOMIC, res, 0);
  e->name = n->kids[0]->text;
  e->nlen = n->kids[0]->len;
  cs_add (e, a[0]);
  if (f == 1) { if (na > 1) cs_add (e, a[1]); }
  else if (f == 2 || f == 3 || f == 4 || f == 5) { if (na > 2) cs_add (e, a[2]); cs_add (e, a[1]); }
  else if (f == 6) { if (na > 3) cs_add (e, a[3]); cs_add (e, a[1]); cs_add (e, a[2]); }
  else if (f == 7) { if (na > 5) { cs_add (e, a[4]); cs_add (e, a[1]); cs_add (e, a[5]); cs_add (e, a[2]); cs_add (e, a[3]); } }
  /* (of a volatile of a typedef's, which clang does not take off: pthread_spin_lock's; a no-op cast does) */
  if ((f == 1 || f == 5) && !(cs_canon (a[0]->t)->to->q & Q_VOLATILE) && (cs_canon (cs_canon (a[0]->t)->to)->q & Q_VOLATILE)) { e->t = cs_qual (res, Q_VOLATILE); return cs_ice (e, res, CK_NOOP); }
  return e;
}
/* a transparent union parameter: the argument as the member it fits, in a compound literal */
static struct cs_ex *cs_param_conv (struct cs_ty *pt, struct cs_ex *a)
{
  struct cs_ty *c = cs_canon (pt);
  if (c->k == TY_PTR && c->ref) return cx_bind (pt, a, a->src);
  /* (C++: a class with copy members passed by value is a class value its copy or move constructor builds in the caller,
     who destroys it at the end of the full expression; ttpc passes that temporary by its address, Q8's step C) */
  if (T->cxx) { struct cs_ex *bv = cx_byval_arg (pt, a); if (bv) return bv; }
  if (c->k == TY_UNION && c->rec->transparent && !cs_same_ty (cs_unqual (pt), cs_unqual (a->t))) {
    struct cs_field *f = c->rec->first;
    struct cs_ex *r = cs_rv (a);
    while (f) {
      struct cs_ty *ft = cs_canon (f->t);
      if ((ft->k == TY_PTR && (cs_is_npc (a) || (cs_is_ptr (r->t) && (cs_compatible (cs_unqual (cs_canon (ft->to)), cs_unqual (cs_canon (cs_canon (r->t)->to))) || cs_is_void (ft->to) || cs_is_void (cs_canon (r->t)->to)))))
          || cs_same_ty (cs_unqual (ft), cs_unqual (r->t))) {
        struct cs_ex *il, *clit;
        struct cs_ex *x = cs_ice (r, f->t, cs_is_ptr (r->t) ? (cs_cvr_similar (r->t, f->t) ? CK_NOOP : CK_BITCAST) : cs_is_npc (a) ? CK_NULLTOPOINTER : CK_INTEGRALTOPOINTER);
        il = cs_mk1 (E_INIT, pt, 0, x);
        il->fd = f;
        clit = cs_mk1 (E_CLIT, pt, 0, il);
        return clit;
      }
      f = f->nxt;
    }
  }
  return cs_assign_conv (cs_unqual (pt), a);
}
static struct cs_decl *cs_overload (struct cs_decl *d, struct cs_ex *a)
{
  /* clang-prelude.h's __builtin_stdc_* overloads: the one of the argument's type */
  struct cs_decl *x = d;
  struct cs_ty *at = cs_unqual (cs_canon (cs_rv (a)->t));
  while (x) {
    if (x->t->np > 0 && cs_same_ty (cs_unqual (x->t->ps[0]), at)) return x;
    x = x->prev;
  }
  return d;
}
static struct cs_ex *cs_call (struct node *n)
{
  struct node *c = n->kids[0];
  struct cs_ex *f, *e, **args;
  struct cs_ty *ft;
  struct cs_decl *d = 0;
  long i, na = n->count - 1;
  int rule = BA_NORMAL;
  /* (any count of arguments: curl's lib557, curl_msnprintf of 131, its MAX_PARAMETERS 128 test) */
  args = alloc ((na + 1) * sizeof (struct cs_ex *));
  if (cs_is_ident (c)) {
    int form = cs_atomic_form (c->text, c->len);
    if (form) return cs_atomic_call (n, form);
  }
  /* (C++, Q9: a call of a name alone that names no block's declaration, nothing but functions: its arguments' classes'
     namespaces' functions of its name too (argument-dependent lookup), its arguments read first) */
  {
    struct cs_decl *adlc[256];
    long nadl = 0, k;
    int adl = 0, found = 0;
    if (T->cxx && cs_is_ident (c) && !same (c->text, c->len, "__func__") && !(T->cls && cx_member_named (c))) {
      struct cs_bind *b = cs_nlook_b (c->text, c->len, 0);
      found = b != 0;
      adl = !b || (b->level == 0 && cs_is_fnbind (b));
    }
    if (adl) {
      i = 0;
      while (i < na) { args[i] = cs_ex_of (n->kids[i + 1]); i++; }
      cx_adl (c->text, c->len, args, na, c);
      nadl = cx_adl_n;
      k = 0;
      while (k < nadl) { adlc[k] = cx_adl_c[k]; k++; }
    }
    /* (C++: no implicit declaration; a method named alone inside a method is this object's, cx_member_named) */
    if (cs_is_ident (c) && !cs_nlook (c->text, c->len, 0) && !same (c->text, c->len, "__func__") && !(T->cxx && T->cls && cx_member_named (c)) && !nadl) {
      /* C89's implicit declaration, int f (), which clang makes too (a builtin of gcc's it has not) */
      struct cs_decl *idecl = alloc (sizeof (struct cs_decl));
      struct cs_ty *ityp = cs_ty_new (TY_FUNC);
      ityp->to = T->intt;
      idecl->k = DK_FUNC; idecl->name = c->text; idecl->nlen = c->len; idecl->t = ityp;
      cs_bind (idecl->name, idecl->nlen, 0, idecl);
    }
    if (!adl) {
      i = 0;
      while (i < na) { args[i] = cs_ex_of (n->kids[i + 1]); i++; }
    }
    if (nadl && !found) f = cs_ref (adlc[0]); else f = cs_ex_of (c);
    k = 0;
    while (k < nadl) { cx_adl_c[k] = adlc[k]; k++; }
    cx_adl_n = nadl;
  }
  /* (C++: a call of a class's object, d (3), is its operator() (Q6)) */
  if (T->cxx && cx_op_kind (f) == 2) {
    cx_adl_n = 0;
    struct cs_ex *ops[65];
    ops[0] = f;
    i = 0;
    while (i < na) { ops[i + 1] = args[i]; i++; }
    return cx_operator ((unsigned char *) "()", 2, ops, na + 1, 0, c);
  }
  /* (C++: of overloads, the one the arguments mean, Q5) */
  if (T->cxx) f = cx_call_pick (f, args, na, c);
  /* (C++: the arguments a call leaves out are its function's or method's defaults, written out, Q12) */
  if (T->cxx && (f->k == E_REF || f->k == E_MEM) && f->d && f->d->k == DK_FUNC) na = cx_dflt_fill (f->d, &args, na, c);
  if (f->k == E_REF && f->d && f->d->k == DK_FUNC && f->d->prev && na > 0 && f->nlen > 15 && same (f->name, 15, "__builtin_stdc_")) {
    f->d = cs_overload (f->d, args[0]);
    f->t = f->d->t;
  }
  if (f->k == E_REF && f->d && f->d->builtin) {
    d = f->d;
    f = cs_cast_force (f, cs_ptr_to (d->t), CK_BUILTINFNTOFNPTR);
    ft = cs_canon (d->t);
    rule = cs_builtin_rule (d);
  } else {
    f = cs_rv (f);
    ft = cs_canon (f->t);
    if (ft->k == TY_PTR) ft = cs_canon (ft->to);
  }
  if (ft->k != TY_FUNC) cs_fail ("a call of what is not a function", c);
  /* (C++: more arguments than a function or method without ... has parameters: g++ stops (too many arguments, no matching function); a method that a
     class's own hides is no candidate: Q18's b.area (3)) */
  if (T->cxx && rule == BA_NORMAL && ft->proto && !ft->var && na > ft->np) cs_fail ("a call with more arguments than its function has parameters (g++: too many arguments, no matching function)", c);
  /* (__builtin_complex (a, b): its arguments as they are, no default promotion: CMPLXF's are floats) */
  if (cs_is_ident (c) && same (c->text, c->len, "__builtin_complex")) rule = BA_RVALUE;
  if (T->cxx) cx_auto_used (ft, c);
  e = cs_mk (E_CALL, cs_unqual (ft->to), 0);
  cs_add (e, f);
  if (rule == BA_UAC && na == 2) cs_uac (&args[0], &args[1], 0);
  i = 0;
  while (i < na) {
    struct cs_ex *a = args[i];
    if (rule == BA_NONE && i < ft->np && T->target == 1) a = cs_rv (a);
    else if (rule == BA_NONE || rule == BA_UAC) ;
    else if (rule == BA_RVALUE) a = cs_rv (a);
    else if (rule == BA_FPCLASS && (i == na - 1)) a = cs_uuc (a);
    else if (ft->proto && i < ft->np) a = cs_param_conv (ft->ps[i], a);
    else a = cs_arg_promo (a);
    cs_add (e, a);
    i++;
  }
  /* (__builtin_complex (a, b), C's CMPLX: the complex type of its parts' type) */
  if (cs_is_ident (c) && same (c->text, c->len, "__builtin_complex") && na == 2) {
    struct cs_ty *ct = cs_ty_new (TY_COMPLEX);
    ct->to = cs_canon (cs_unqual (args[0]->t));
    e->t = ct;
  }
  /* (__builtin_tgmath, tgmath.h's: of the function C's rule takes, its result's type, not the double the
     prelude declares: a long double argument where the functions' parameters differ takes the third, a double
     or an integer the second, else the float one; test-tgmath-ret's sizeof (ilogb (x)), an int) */
  if (cs_is_ident (c) && same (c->text, c->len, "__builtin_tgmath")) {
    long nf = 0, q = 0, r = 0;
    int cxa = 0;
    while (nf < na && cs_canon (args[nf]->t)->k == TY_FUNC) nf++;
    if (nf >= 3) {
      struct cs_ty *t0 = cs_canon (args[0]->t), *t1 = cs_canon (args[1]->t), *t2 = cs_canon (args[2]->t);
      while (q < na - nf && q < t0->np && q < t1->np) {
        if (!cs_same_ty (cs_canon (t0->ps[q]), cs_canon (t1->ps[q]))) {
          /* (a complex argument by its parts' type: carg's) */
          struct cs_ty *at = cs_canon (args[nf + q]->t);
          int k = at->k == TY_COMPLEX ? cs_kind (at->to) : cs_kind (at);
          long rk = 1;
          if (at->k == TY_COMPLEX) cxa = 1;
          if (k == TY_FLOAT) rk = 0;
          else if (k == TY_LDOUBLE) rk = 2;
          if (rk > r) r = rk;
        }
        q++;
      }
      /* (the real functions, then the complex ones, cos's and ccos's: a complex argument takes a complex one,
         C's rule, the first that takes a complex parameter, then as many on as the real one: tgmath.h names
         six, or sixteen with the _FloatN ones (test-tgmath's ccos); csema's cl_tgmath picks the same) */
      long cx0 = -1, k;
      for (k = 0; k < nf && cx0 < 0; k++) {
        struct cs_ty *ft = cs_canon (args[k]->t);
        long p;
        for (p = 0; p < ft->np; p++) if (cs_canon (ft->ps[p])->k == TY_COMPLEX) cx0 = k;
      }
      if (cxa && cx0 >= 0 && cx0 + r < nf) e->t = cs_unqual (cs_canon (args[cx0 + r]->t)->to);
      else if (r == 0) e->t = cs_unqual (t0->to);
      else if (r == 1) e->t = cs_unqual (t1->to);
      else e->t = cs_unqual (t2->to);
    }
  }
  /* (C++: a call that returns a reference is the object it names, f / x / * pointer) */
  if (T->cxx && cx_is_ref (e->t)) return cx_deref (e);
  /* (C++, Q15: a class result's destructor, where its temporary is made) */
  if (T->cxx) cx_acc_dtor (e->t, c);
  return e;
}

/* ---- members ---- */
static struct cs_field *cs_find_field (struct cs_rec *r, unsigned char *p, long n, struct cs_field **path, long *np)
{
  struct cs_field *f = r->first;
  while (f) {
    if (f->isbase) ;
    else if (f->name) { if (cs_eqb (f->name, f->nlen, p, n)) return f; }
    else if (f->width < 0 && cs_is_rec (f->t) && *np < 16) {
      long save = *np;
      struct cs_field *x;
      path[(*np)++] = f;
      x = cs_find_field (cs_canon (f->t)->rec, p, n, path, np);
      if (x) return x;
      *np = save;
    }
    f = f->nxt;
  }
  return 0;
}
static struct cs_ex *cs_member_of (struct cs_ex *b, int arrow, struct node *nm);
/* C++ (M2 Q18): the base subobject of b (of class r, through -> if arrow): a member without a name, the base's field */
static struct cs_ex *cx_base_sub (struct cs_ex *b, int arrow, struct cs_rec *r) { return cx_base_subk (b, arrow, r, 0); }
/* M2 Q21: the subobject of b's base k (r's bases[k]), its field */
static struct cs_ex *cx_base_subk (struct cs_ex *b, int arrow, struct cs_rec *r, int k)
{
  struct cs_ty *rty, *t;
  struct cs_ex *m;
  int lv;
  if (arrow) { b = cs_rv (b); rty = cs_canon (cs_canon (b->t)->to); lv = 1; }
  else { rty = cs_canon (b->t); lv = b->lv; }
  t = cs_qual (r->bfld[k]->t, cs_quals (rty));
  m = cs_mk1 (E_MEM, t, lv, b);
  m->fd = r->bfld[k];
  m->arrow = arrow;
  return m;
}
/* C++ (M2 Q18): b (of class from, through -> if *arrow) as its base subobject of class to, through its bases; 0 if to is
   no base of from */
static struct cs_ex *cx_up_to (struct cs_ex *b, int *arrow, struct cs_rec *from, struct cs_rec *to)
{
  /* (M2 Q24: through bases that may be used here) */
  if (cx_derives (from, to)) cx_up_check (from, to, b->src);
  while (from != to) {
    /* (M2 Q21: through the base that is to or has it; to twice in from is an ambiguous base, as g++ says) */
    int k = 0, n = cx_base_to (from, to, &k);
    if (!n) return 0;
    if (n > 1) cx_ambiguous_base (from, to, b->src);
    b = cx_base_subk (b, *arrow, from, k);
    *arrow = 0;
    from = from->bases[k];
  }
  return b;
}
/* C++ (M2 Q18): o's member named by its class r (q.Shape::area, Shape::area in a method): looked up from r, its node
   marked as named by r */
static struct cs_ex *cx_qmember (struct cs_ex *o, int arrow, struct cs_rec *from, struct cs_rec *r, struct node *nm, struct node *where)
{
  struct cs_ex *e = cx_up_to (o, &arrow, from, r), *x;
  if (!e) cs_fail ("a member named by a class that is no base of the object's class (g++: is not a base of)", where);
  e = cs_member_of (e, arrow, nm);
  x = e;
  while ((x->k == E_ICE || x->k == E_PAREN || x->k == E_UN) && x->nk) x = x->kid[0];
  if (x->k == E_MEM) x->qcls = r;
  return e;
}
static struct cs_ex *cs_member (struct node *n, int arrow) { return cs_member_of (cs_ex_of (n->kids[0]), arrow, n->kids[1]); }
static struct cs_ex *cs_member_of (struct cs_ex *b, int arrow, struct node *nm)
{
  struct cs_ty *rty;
  struct cs_field *path[17], *f;
  long np = 0, i = 0;
  int q, lv;
  if (arrow && T->cxx && cx_op_kind (b) == 2) cs_fail ("not yet: -> of a class's object (its operator->)", nm);
  if (arrow) { b = cs_rv (b); rty = cs_canon (cs_canon (b->t)->to); lv = 1; }
  else { rty = cs_canon (b->t); lv = b->lv; }
  if (rty->k != TY_STRUCT && rty->k != TY_UNION) cs_fail ("a member of what is not a struct", nm);
  /* (C++, M2 Q18: q.Shape::area, a member named by its class) */
  if (T->cxx && cs_is (nm, "::") && nm->count >= 2) {
    struct cs_nsp *qs;
    struct cs_rec *r;
    struct node *cq = nd ("::");
    long k = 0;
    while (k < nm->count - 1) { nd_add (cq, nm->kids[k]); k++; }
    r = cx_names_rec (cq->count == 1 ? cq->kids[0] : cq);
    if (!r) cs_fail ("a member named by what is no class", nm);
    return cx_qmember (b, arrow, rty->rec, r, nm->kids[nm->count - 1], nm);
  }
  q = cs_quals (rty);
  f = cs_find_field (rty->rec, nm->text, nm->len, path, &np);
  if (!f && T->cxx) { struct cs_ex *me = cx_method_ref (b, arrow, rty->rec, nm); if (me) return me; }
  if (!f && T->cxx) { struct cs_ex *se = cx_static_on (b, rty->rec, nm); if (se) return se; }
  /* (C++, M2 Q24: a field a using-declaration of the class brings: its access the using's, its base's as it is) */
  if (!f && T->cxx && cx_using_of (rty->rec, nm->text, nm->len)) {
    struct cx_using *u = cx_using_of (rty->rec, nm->text, nm->len);
    struct cs_ex *ue;
    int ar = arrow;
    cx_using_acc (rty->rec, u, nm);
    cx_nohop++;
    ue = cx_up_to (b, &ar, rty->rec, u->from);
    ue = cs_member_of (ue, ar, nm);
    cx_nohop--;
    return ue;
  }
  /* (C++, M2 Q18: a name the class does not declare is its base's, through the base subobject: no hop in the tree;
     M2 Q24: through a base that may be used here) */
  if (!f && T->cxx && rty->rec->base && cx_name_k (rty->rec, nm->text, nm->len, nm) >= 0) {
    struct cs_ex *be;
    /* (M2 Q21: through the base that has the name) */
    int bk = cx_name_k (rty->rec, nm->text, nm->len, nm);
    cx_hop_check (rty->rec, bk, cx_mdepth == 0, nm->text, nm->len, nm);
    cx_mdepth++;
    be = cs_member_of (cx_base_subk (b, arrow, rty->rec, bk), 0, nm);
    cx_mdepth--;
    return be;
  }
  if (!f) cs_fail ("no such member", nm);
  /* (C++, Q15: a field that is not public, of an anonymous member's the member's) */
  if (T->cxx) cx_acc_field (rty->rec, np ? path[0] : f, nm);
  path[np] = f;
  while (i <= np) {
    struct cs_field *g = path[i];
    struct cs_ty *t = cs_qual (g->t, q);
    struct cs_ex *m = cs_mk1 (E_MEM, t, lv, b);
    m->name = g->name;
    m->nlen = g->nlen;
    m->fd = g;
    m->arrow = i == 0 && arrow;
    q = cs_quals (t);
    b = m;
    i++;
  }
  /* (C++: a field that is a reference is the object it names) */
  if (T->cxx && cx_is_ref (b->t)) return cx_deref (b);
  return b;
}

/* ---- operators ---- */
static struct cs_ex *cs_bin (char *op, struct cs_ty *t, struct cs_ex *l, struct cs_ex *r)
{
  struct cs_ex *e = cs_mk (E_BIN, t, 0);
  cs_named (e, op);
  cs_add (e, l);
  cs_add (e, r);
  return e;
}
static struct cs_ex *cs_compare (char *op, struct cs_ex *l, struct cs_ex *r)
{
  if (cs_is_arith (l->t) && cs_is_arith (r->t)) { cs_uac (&l, &r, 0); return cs_bin (op, T->intt, l, r); }
  l = cs_rv (l);
  r = cs_rv (r);
  /* (two vectors: a vector of the signed integers of the elements' size, clang's GetSignedVectorType) */
  if (cs_kind (l->t) == TY_VECTOR) {
    struct cs_ty *v = cs_ty_new (TY_VECTOR);
    long es = cs_ty_size (cs_canon (l->t)->to);
    v->n = cs_canon (l->t)->n;
    v->to = cs_basic (es == 8 ? TY_LLONG : es == 4 ? TY_INT : es == 2 ? TY_SHORT : TY_CHAR);
    return cs_bin (op, v, l, r);
  }
  {
    int ln = cs_is_npc (l), rn = cs_is_npc (r);
    if (cs_is_ptr (l->t) && cs_is_ptr (r->t)) {
      if (!cs_same_ty (cs_canon (cs_canon (l->t)->to), cs_canon (cs_canon (r->t)->to))) {
        int kk = CK_BITCAST;
        if (cs_ptr_as (l->t) != cs_ptr_as (r->t)) kk = CK_ADDRESSSPACECONVERSION;
        if (ln && !rn) l = cs_ice (l, r->t, kk); else r = cs_ice (r, l->t, kk);
      }
    } else if (cs_is_ptr (l->t) && cs_is_int (r->t)) r = cs_ice (r, l->t, rn ? CK_NULLTOPOINTER : CK_INTEGRALTOPOINTER);
    else if (cs_is_int (l->t) && cs_is_ptr (r->t)) l = cs_ice (l, r->t, ln ? CK_NULLTOPOINTER : CK_INTEGRALTOPOINTER);
  }
  return cs_bin (op, T->intt, l, r);
}
static struct cs_ex *cs_binary (char *op, struct cs_ex *l, struct cs_ex *r)
{
  struct cs_ty *t;
  if (same ((unsigned char *) op, cstrlen (op), "<") || same ((unsigned char *) op, cstrlen (op), ">") || same ((unsigned char *) op, cstrlen (op), "<=")
      || same ((unsigned char *) op, cstrlen (op), ">=") || same ((unsigned char *) op, cstrlen (op), "==") || same ((unsigned char *) op, cstrlen (op), "!="))
    return cs_compare (op, l, r);
  if (op[0] == '&' && op[1] == '&') { l = cs_uuc (l); r = cs_uuc (r); return cs_bin (op, T->intt, l, r); }
  if (op[0] == '|' && op[1] == '|') { l = cs_uuc (l); r = cs_uuc (r); return cs_bin (op, T->intt, l, r); }
  if (op[0] == ',') { l = cs_ignored (l); r = cs_rv (r); return cs_bin (op, r->t, l, r); }
  if ((op[0] == '<' || op[0] == '>') && op[1]) { l = cs_uuc (l); r = cs_uuc (r); return cs_bin (op, l->t, l, r); }
  t = cs_uac (&l, &r, 0);
  if (t && cs_is_arith (t)) return cs_bin (op, t, l, r);
  if (op[0] == '+') { if (cs_is_ptr (l->t)) return cs_bin (op, l->t, l, r); return cs_bin (op, r->t, l, r); }
  if (op[0] == '-') {
    if (cs_is_ptr (l->t) && cs_is_ptr (r->t)) return cs_bin (op, T->ptrdifft, l, r);
    return cs_bin (op, l->t, l, r);
  }
  return cs_bin (op, t ? t : l->t, l, r);
}
static struct cs_ex *cs_cassign (struct node *n, struct cs_ex *l, struct cs_ex *r)
{
  unsigned char *o = n->text;
  struct cs_ty *ct = 0, *clhs = 0;
  struct cs_ex *e;
  if (o[0] == '<' || o[0] == '>') {
    struct cs_ex *x = cs_uuc (l);
    ct = x->t;
    clhs = ct;
    r = cs_uuc (r);
  } else if (o[0] == '+' || o[0] == '-') {
    ct = cs_uac (&l, &r, 1);
    if (ct && cs_is_arith (ct)) clhs = ct;
    else {
      struct cs_ty *bfp = cs_bitfield_promo (l);
      clhs = l->t;
      if (bfp) clhs = bfp;
      else if (cs_is_int (l->t) && cs_promotable (l->t)) clhs = cs_promoted (l->t);
      ct = l->t;
    }
  } else { ct = cs_uac (&l, &r, 1); clhs = ct; }
  e = cs_mk (E_CASS, cs_unqual (l->t), 0);
  e->name = n->text;
  e->nlen = n->len;
  e->lhsty = l->t;
  if (clhs) e->lhsty = clhs;
  e->resty = l->t;
  if (ct) e->resty = ct;
  cs_add (e, l);
  cs_add (e, r);
  return e;
}
static struct cs_ty *cs_ptr_arms (struct cs_ex **l, struct cs_ex **r)
{
  struct cs_ty *lp = cs_canon (cs_canon ((*l)->t)->to), *rp = cs_canon (cs_canon ((*r)->t)->to), *res;
  int ql = cs_quals (lp), qr = cs_quals (rp);
  if (cs_is_void (lp) && cs_kind (rp) != TY_FUNC) {
    res = cs_ptr_to (cs_qual (lp, qr));
    *l = cs_ice (*l, res, CK_NOOP);
    *r = cs_ice (*r, res, CK_BITCAST);
    return res;
  }
  if (cs_is_void (rp) && cs_kind (lp) != TY_FUNC) {
    res = cs_ptr_to (cs_qual (rp, ql));
    *r = cs_ice (*r, res, CK_NOOP);
    *l = cs_ice (*l, res, CK_BITCAST);
    return res;
  }
  if (cs_compatible (cs_unqual (lp), cs_unqual (rp))) {
    res = cs_ptr_to (cs_qual (cs_composite (cs_unqual (cs_canon ((*l)->t)->to), cs_unqual (cs_canon ((*r)->t)->to)), ql | qr));
    *l = cs_ice (*l, res, CK_BITCAST);
    *r = cs_ice (*r, res, CK_BITCAST);
    return res;
  }
  res = T->vptr;
  *l = cs_ice (*l, res, CK_BITCAST);
  *r = cs_ice (*r, res, CK_BITCAST);
  return res;
}
static struct cs_ty *cs_arms (struct cs_ex **l, struct cs_ex **r)
{
  struct cs_ty *lt, *rty;
  /* (C++: two values of one scoped enum are of it, Q14) */
  if (T->cxx && cx_scoped ((*l)->t) && cx_scoped ((*l)->t) == cx_scoped ((*r)->t)) { *l = cs_rv (*l); *r = cs_rv (*r); return cs_unqual ((*l)->t); }
  *l = cs_uuc (*l);
  *r = cs_uuc (*r);
  lt = (*l)->t;
  rty = (*r)->t;
  if (cs_is_arith (lt) && cs_is_arith (rty)) {
    struct cs_ty *t = cs_uac (l, r, 0);
    int k;
    k = cs_scalar_kind (l, t);
    *l = cs_ice (*l, t, k);
    k = cs_scalar_kind (r, t);
    *r = cs_ice (*r, t, k);
    return t;
  }
  if (cs_is_rec (lt) && cs_is_rec (rty) && cs_canon (lt)->rec == cs_canon (rty)->rec) return cs_unqual (lt);
  if (cs_is_void (lt) || cs_is_void (rty)) {
    struct cs_ty *t = cs_is_void (rty) ? rty : lt;
    if (cs_is_void (lt) && cs_is_void (rty)) t = lt;
    *l = cs_ice (*l, t, CK_TOVOID);
    *r = cs_ice (*r, t, CK_TOVOID);
    return t;
  }
  if (cs_is_ptr (lt) && cs_is_npc (*r)) { *r = cs_ice (*r, lt, CK_NULLTOPOINTER); return lt; }
  if (cs_is_ptr (rty) && cs_is_npc (*l)) { *l = cs_ice (*l, rty, CK_NULLTOPOINTER); return rty; }
  if (cs_is_ptr (lt) && cs_is_ptr (rty)) return cs_ptr_arms (l, r);
  if (cs_is_ptr (lt) && cs_is_int (rty)) { *r = cs_ice (*r, lt, CK_INTEGRALTOPOINTER); return lt; }
  if (cs_is_ptr (rty) && cs_is_int (lt)) { *l = cs_ice (*l, rty, CK_INTEGRALTOPOINTER); return rty; }
  return lt;
}
static struct cs_ex *cs_unary (struct node *n)
{
  struct cs_ex *o, *e;
  unsigned char *t = n->text;
  long len = n->len;
  if (same (t, len, "&&")) { e = cs_mk (E_ADDRLABEL, T->vptr, 0); e->name = n->kids[0]->text; e->nlen = n->kids[0]->len; e->lk = cs_label_k (e->name, e->nlen); return e; }
  o = cs_ex_of (n->kids[0]);
  /* (C++: an operator on a class or enum operand: its operator function's call, Q6) */
  if (T->cxx && cx_op_kind (o)) {
    struct cs_ex *x = 0;
    if (same (t, len, "post ++") || same (t, len, "post --")) x = cx_operator (t + 5, 2, &o, 1, 1, n);
    else if (same (t, len, "&") || same (t, len, "*") || same (t, len, "+") || same (t, len, "-") || same (t, len, "~") || same (t, len, "!")
             || same (t, len, "++") || same (t, len, "--")) x = cx_operator (t, len, &o, 1, 0, n);
    if (x) return x;
  }
  if (same (t, len, "&")) { e = cs_mk1 (E_UN, cs_ptr_to (o->t), 0, o); return cs_named (e, "&"); }
  if (same (t, len, "*")) {
    struct cs_ty *p;
    o = cs_uuc (o);
    p = cs_canon (o->t);
    if (p->k != TY_PTR) cs_fail ("* of what is not a pointer", n);
    e = cs_mk1 (E_UN, p->to, !(cs_kind (p->to) == TY_FUNC || (cs_is_void (p->to) && !cs_quals (p->to))), o);
    return cs_named (e, "*");
  }
  if (same (t, len, "+") || same (t, len, "-") || same (t, len, "~")) { o = cs_uuc (o); e = cs_mk1 (E_UN, o->t, 0, o); e->name = t; e->nlen = len; return e; }
  if (same (t, len, "!")) { o = cs_rv (o); e = cs_mk1 (E_UN, T->intt, 0, o); return cs_named (e, "!"); }
  if (T->cxx && (same (t, len, "++") || same (t, len, "--") || same (t, len, "post ++") || same (t, len, "post --"))) cx_ce_write (o, n);
  if (same (t, len, "++") || same (t, len, "--")) { e = cs_mk1 (E_UN, cs_unqual (o->t), 0, o); e->name = t; e->nlen = len; return e; }
  if (same (t, len, "post ++")) { e = cs_mk1 (E_UN, cs_unqual (o->t), 0, o); return cs_named (e, "post++"); }
  if (same (t, len, "post --")) { e = cs_mk1 (E_UN, cs_unqual (o->t), 0, o); return cs_named (e, "post--"); }
  if (same (t, len, "__extension__")) { e = cs_mk1 (E_UN, o->t, o->lv, o); return cs_named (e, "__extension__"); }
  if (t[0] == '_' && t[2] == 'r') {
    struct cs_ty *ty = cs_is_complex (o->t) ? cs_canon (o->t)->to : o->t;
    e = cs_mk1 (E_UN, ty, o->lv, o);
    return cs_named (e, "__real");
  }
  if (t[0] == '_' && t[2] == 'i') {
    struct cs_ty *ty = cs_is_complex (o->t) ? cs_canon (o->t)->to : o->t;
    e = cs_mk1 (E_UN, ty, o->lv && cs_is_complex (o->t), o);
    return cs_named (e, "__imag");
  }
  cs_fail ("an operator csema does not know", n);
  return 0;
}
/* the alignment of a variable or member, as gcc's __alignof__ of it, where it is not its type's: with _Alignas or aligned (N),
   the larger of that and its type's; a member of a packed struct (or packed itself), its aligned (N) or 1 (struct
   __attribute__ ((packed)) p { char c; int m; }, __alignof__ of a p's m is 1); else 0, its type's. Parentheses and implicit
   casts around it are looked through */
static long long cs_al_own (struct cs_ex *a)
{
  while ((a->k == E_PAREN || a->k == E_ICE) && a->nk) a = a->kid[0];
  if (a->k == E_REF && a->d && a->d->algn) return a->d->algn > cs_ty_align (a->t) ? a->d->algn : cs_ty_align (a->t);
  if (a->k == E_MEM && a->fd && a->nk && a->fd->width < 0) {
    struct cs_ty *bt = cs_canon (a->kid[0]->t);
    struct cs_rec *r = a->arrow ? (bt->to ? cs_canon (bt->to)->rec : 0) : bt->rec;
    if (a->fd->packed || (r && r->packed)) return a->fd->algn ? a->fd->algn : 1;
    if (a->fd->algn) return a->fd->algn > cs_ty_align (a->t) ? a->fd->algn : cs_ty_align (a->t);
  }
  return 0;
}
static struct cs_ex *cs_size_of (struct node *n)
{
  struct node *k = n->kids[0];
  struct cs_ex *e = cs_mk (E_SIZEOF, T->sizet, 0);
  struct cs_ty *t;
  int isal = n->text[0] == '_' || n->text[0] == 'a';
  if (same (n->text, n->len, "sizeof")) { cs_named (e, "sizeof"); isal = 0; }
  else if (same (n->text, n->len, "_Alignof") || same (n->text, n->len, "alignof")) cs_named (e, "alignof");
  else cs_named (e, "__alignof");
  /* (a type name has its specifiers under it: a variable named type, coreutils stat.c's sizeof type * 8, is a leaf) */
  if (cs_is (k, "type") && k->count) { t = cs_type_in_ex (k); e->lhsty = t; }
  else {
    struct cs_ex *a = cs_ex_of (k);
    cs_add (e, a);
    t = a->t;
    if (isal && cs_al_own (a)) { e->val = cs_al_own (a); e->isval = 1; return e; }
  }
  e->val = isal ? cs_ty_align (t) : cs_ty_size (t);
  e->isval = !(cs_canon (t)->k == TY_ARRAY && cs_canon (t)->n == -2);
  return e;
}
static struct cs_ex *cs_cast_v (struct node *n, struct cs_ty *t, struct cs_ex *v);
static struct cs_ex *cs_cast (struct node *n) { return cs_cast_v (n, cs_type_in_ex (n->kids[0]), cs_ex_of (n->kids[1])); }
/* C's cast (T) v of the node n (C++: the casts by name too, cx_named_cast) */
static struct cs_ex *cs_cast_v (struct node *n, struct cs_ty *t, struct cs_ex *v)
{
  struct cs_ex *e;
  int k;
  /* (C++: a cast of a class value to another type, or of a value to a class: its user-defined conversion, explicit ones
     too (Q7); a class's value is the constructor's, no cast) */
  /* (C++: an object cast to its class's && ((Buf &&) a, what std::move gives): the object, bound as one, but an rvalue in
     overloading, so a move constructor or move assignment takes it, Q8) */
  if (T->cxx && v->lv && v->t && cs_canon (t)->k == TY_PTR && cs_canon (t)->ref == 2 && cs_is_rec (v->t)
      && cs_same_ty (cs_canon (cs_unqual (cs_canon (t)->to)), cs_canon (cs_unqual (v->t)))) {
    struct cs_ex *x = alloc (sizeof (struct cs_ex));
    *x = *v;
    x->lv = 0;
    x->xv = 1;
    return x;
  }
  /* (C++, M2 Q18: an object cast to its base's & or && ((Shape &&) sq): its base subobject, an rvalue in overloading for &&) */
  if (T->cxx && v->lv && v->t && cs_canon (t)->k == TY_PTR && cs_canon (t)->ref && cs_is_rec (v->t) && cs_is_rec (cs_canon (t)->to)
      && cs_canon (v->t)->rec && cs_canon (cs_canon (t)->to)->rec && cs_canon (v->t)->rec != cs_canon (cs_canon (t)->to)->rec
      && cx_derives (cs_canon (v->t)->rec, cs_canon (cs_canon (t)->to)->rec)) {
    int ar = 0;
    struct cs_ex *b = cx_up_to (v, &ar, cs_canon (v->t)->rec, cs_canon (cs_canon (t)->to)->rec), *x = alloc (sizeof (struct cs_ex));
    *x = *b;
    if (cs_canon (t)->ref == 2) { x->lv = 0; x->xv = 1; }
    return x;
  }
  if (T->cxx && !cs_is_void (t) && v->t && (cs_is_rec (t) || cs_is_rec (v->t)) && !cs_same_ty (cs_canon (cs_unqual (t)), cs_canon (cs_unqual (v->t)))) {
    struct cs_ex *u = cx_user_conv (t, v, 1, n);
    if (!u) cs_fail ("a cast that no constructor or conversion operator makes", n);
    if (cs_is_rec (t)) return u;
    v = u;
  }
  if (cs_is_void (t)) { v = cs_ignored (v); k = CK_TOVOID; }
  else {
    v = cs_rv (v);
    if (cs_kind (t) == TY_VECTOR || cs_kind (v->t) == TY_VECTOR) k = cs_is_scalar (v->t) && cs_kind (t) == TY_VECTOR && cs_ty_size (v->t) != cs_ty_size (t) ? CK_VECTORSPLAT : CK_BITCAST;
    else if (!cs_is_scalar (t)) k = cs_is_rec (t) && cs_same_ty (cs_unqual (t), cs_unqual (v->t)) ? CK_NOOP : cs_kind (t) == TY_UNION ? CK_TOUNION : CK_NOOP;
    else k = cs_scalar_kind (&v, t);
  }
  e = cs_mk1 (E_CAST, cs_unqual (t), 0, v);
  e->op = k;
  return e;
}
static struct cs_ex *cs_offset_of (struct node *n)
{
  struct cs_ty *t = cs_type_in_ex (n->kids[0]);
  struct cs_ex *e = cs_mk (E_OFFSETOF, T->sizet, 0);
  e->lhsty = t;
  long long off = 0;
  long i = 1;
  while (i < n->count) {
    struct node *k = n->kids[i];
    struct cs_ty *c = cs_canon (t);
    if (cs_is (k, "[]")) {
      long long v = 0;
      struct cs_ex *x = cs_lval_conv (cs_ex_of (k->kids[0]));
      cs_add (e, x);
      cs_eval (x, &v);
      if (c->k == TY_ARRAY) { t = c->to; off += v * cs_ty_size (t) * 8; }
    } else {
      struct node *nm = cs_is (k, ".") ? k->kids[0] : k;
      struct cs_field *path[17], *f;
      long np = 0, j = 0;
      if (c->k != TY_STRUCT && c->k != TY_UNION) cs_fail ("offsetof in what is not a struct", nm);
      cs_layout (c->rec);
      f = cs_find_field (c->rec, nm->text, nm->len, path, &np);
      if (!f) cs_fail ("offsetof: no such member", nm);
      if (T->cxx) cx_acc_field (c->rec, np ? path[0] : f, nm);
      while (j < np) { cs_layout (cs_canon (path[j]->t)->rec); off += path[j]->off; j++; }
      off += f->off;
      t = f->t;
    }
    i++;
  }
  e->val = off / 8;
  e->isval = 1;
  e->src = n;
  return e;
}
static struct cs_ex *cs_ex_of1 (struct node *n);
static struct cs_ex *cs_ex_of (struct node *n)
{
  struct cs_ex *e = cs_ex_of1 (n);
  e->paren = c_parens_of (n);
  return e;
}
/* C11's _Generic: the association of x's type (x as its value is, lvalue, array and function conversions made), else its default */
static struct cs_ex *cs_generic (struct node *n)
{
  struct cs_ex *r = cs_rv (cs_ex_of (n->kids[0])), *e;
  struct cs_ty *ct = cs_unqual (cs_canon (r->t));
  long na = n->count - 1, i = 0, sel = 0 - 1, def = 0 - 1;
  struct cs_ty **tys = alloc ((na + 1) * sizeof (struct cs_ty *));
  struct cs_ex **vals = alloc ((na + 1) * sizeof (struct cs_ex *));
  while (i < na) {
    struct node *a = n->kids[i + 1];
    if (cs_is (a->kids[0], "default")) def = i;
    else {
      tys[i] = cs_type_in_ex (a->kids[0]);
      if (sel < 0 && cs_compatible (cs_unqual (cs_canon (tys[i])), ct)) sel = i;
    }
    vals[i] = cs_ex_of (a->kids[1]);
    i++;
  }
  if (sel < 0) sel = def;
  if (sel < 0) c_fail ("a _Generic with no association of its type");
  e = cs_mk (E_GENERIC, vals[sel]->t, vals[sel]->lv);
  cs_add (e, r);
  i = 0;
  while (i < na) { cs_add (e, vals[i]); i++; }
  e->val = sel;
  e->tys = tys;
  return e;
}
static struct cs_ex *cs_ex_of1 (struct node *n)
{
  unsigned char *t = n->text;
  long len = n->len, c = n->count;
  if (cs_is (n, "_Generic")) return cs_generic (n);
  /* (C++, Q9: a qualified name, io::put, ::put: what it names in its namespace) */
  if (T->cxx && c && cs_is (n, "::")) {
    struct cs_bind *b;
    /* (Q13: Pool::count, Pool::left: a class's static member) */
    {
      struct cs_nsp *qs;
      struct cs_rec *r;
      cs_qual_split (n, &qs, &r);
      /* (Q14: Color::red, an enum's constant by its enum's name) */
      if (r && r->k == TY_ENUM) return cx_enum_named (r, n->kids[n->count - 1], n);
      if (r) {
        struct cs_ex *x = cx_static_named (r, n->kids[n->count - 1], 0);
        if (!x) {
          /* (Q16: a constant of a class's unscoped enum by its class, List::big) */
          struct cs_bind *e = cs_qlook_b (n, 0);
          if (e && e->v && ((struct cs_decl *) e->v)->k == DK_ENUMC) return cs_ref (e->v);
          /* (M2 Q18: Shape::area, Shape::id in a method of a class derived from Shape, or of Shape: this object's) */
          if (T->fn && T->fn->cls && T->fn->thisd) {
            struct cs_ex *th = cs_rv (cs_ref (T->fn->thisd)), *e2 = cx_qmember (th, 1, T->fn->cls, r, n->kids[n->count - 1], n), *y = e2;
            while (y->nk && y->kid[0] != th) y = y->kid[0];
            y->bare = 1;
            return e2;
          }
          cs_fail ("a class's member that is not static named by its class outside its methods (g++: invalid use of non-static member)", n);
        }
        return x;
      }
    }
    b = cs_qlook_b (n, 0);
    if (!b || ((struct cs_decl *) b->v)->k == DK_TYPEDEF) cs_fail ("an unknown name", n);
    return cs_ref (b->v);
  }
  if (c == 0 || cs_is (n, "token") || cs_is (n, "str")) return cs_leaf (n);
  if (same (t, len, "()")) return cs_call (n);
  if (same (t, len, ".") && c == 2) return cs_member (n, 0);
  if (same (t, len, "->") && c == 2) return cs_member (n, 1);
  if (same (t, len, "[]") && c == 2) {
    struct cs_ex *l0 = cs_ex_of (n->kids[0]), *l, *r = cs_ex_of (n->kids[1]), *e;
    struct cs_ty *et;
    /* (C++: [] of a class's object, d[1], is its operator[] (Q6)) */
    if (T->cxx && cx_op_kind (l0) == 2) { struct cs_ex *ops[2]; ops[0] = l0; ops[1] = r; return cx_operator ((unsigned char *) "[]", 2, ops, 2, 0, n); }
    /* (a scoped enum's value is no index, Q14) */
    if (T->cxx && (cx_scoped (l0->t) || cx_scoped (r->t))) cx_scoped_fail (n);
    r = cs_rv (r);
    /* (GNU C's subscript of a vector, sincosf_poly.h's p->s2c3[0]: its element, the vector as it is, as clang has it) */
    if (cs_kind (l0->t) == TY_VECTOR) {
      e = cs_mk (E_IDX, cs_canon (l0->t)->to, l0->lv);
      cs_add (e, l0);
      cs_add (e, r);
      return e;
    }
    l = cs_rv (l0);
    et = cs_is_ptr (l->t) ? cs_canon (l->t)->to : cs_is_ptr (r->t) ? cs_canon (r->t)->to : 0;
    if (!et) cs_fail ("[] of what is not a pointer", n);
    e = cs_mk (E_IDX, et, !(cs_kind (et) == TY_FUNC || (cs_is_void (et) && !cs_quals (et))));
    /* (C's i[p], the same as p[i]: the pointer first, as ff indexes it; bash's parse_dparen,
       compoundcmd_top[compoundcmd_lineno].lineno) */
    if (!cs_is_ptr (l->t) && cs_is_ptr (r->t)) { struct cs_ex *x = l; l = r; r = x; e->op = 1; }
    cs_add (e, l);
    cs_add (e, r);
    return e;
  }
  if (same (t, len, "cast")) return cs_cast (n);
  if (T->cxx && (same (t, len, "static cast") || same (t, len, "const cast") || same (t, len, "reinterpret cast"))) return cx_named_cast (n);
  if (same (t, len, "sizeof") || same (t, len, "_Alignof") || same (t, len, "alignof") || same (t, len, "__alignof__") || same (t, len, "__alignof")) return cs_size_of (n);
  if (same (t, len, "construct") && c == 2) return cx_construct (n);
  if (T->cxx && same (t, len, "new")) return cx_new (n);
  if (T->cxx && (same (t, len, "delete") || same (t, len, "delete []"))) return cx_delete (n);
  if (same (t, len, "compound literal")) {
    struct cs_ty *ty = cs_type_in_ex (n->kids[0]);
    struct cs_ex *il = cs_init_braced (ty, n->kids[1]);
    if (!T->fn && il->k == E_INIT) {
      /* a compound literal of static storage: each initializer a constant expression */
      long j = 0;
      while (j < il->nk) { il->kid[j] = cs_constant (il->kid[j]); il->kid[j]->isnull = 1; j++; }
    }
    return cs_mk1 (E_CLIT, cs_canon (ty)->k == TY_ARRAY && cs_canon (ty)->n < 0 ? il->t : ty, 1, il);
  }
  if (same (t, len, "stmt expr")) return cs_stmt_expr (n->kids[0]);
  if (same (t, len, "?") && c == 3) {
    struct cs_ex *cd = cs_uuc (cx_truth (cs_ex_of (n->kids[0]), n->kids[0])), *l = cs_ex_of (n->kids[1]), *r = cs_ex_of (n->kids[2]), *e;
    struct cs_ty *ty = cs_arms (&l, &r);
    e = cs_mk (E_COND, ty, 0);
    cs_add (e, cd);
    cs_add (e, l);
    cs_add (e, r);
    return e;
  }
  if (same (t, len, "?:") && c == 2) {
    struct cs_ex *cm = cs_uuc (cs_ex_of (n->kids[0])), *ov = cs_mk (E_OVE, cm->t, cm->lv), *l = ov, *r = cs_ex_of (n->kids[1]), *e;
    struct cs_ty *ty = cs_arms (&l, &r);
    e = cs_mk (E_BCOND, ty, 0);
    cs_add (e, cm);
    cs_add (e, ov);
    cs_add (e, l);
    cs_add (e, r);
    return e;
  }
  if (same (t, len, "__builtin_offsetof")) return cs_offset_of (n);
  if (same (t, len, "__builtin_va_arg")) {
    struct cs_ex *a = cs_ex_of (n->kids[0]);
    struct cs_ty *ty = cs_type_in_ex (n->kids[1]);
    if (cs_kind (a->t) == TY_ARRAY || T->target == 1) a = cs_rv (a);
    return cs_mk1 (E_VAARG, cs_unqual (ty), 0, a);
  }
  if (same (t, len, "__builtin_types_compatible_p")) {
    struct cs_ty *a = cs_type_in_ex (n->kids[0]), *b = cs_type_in_ex (n->kids[1]);
    struct cs_ex *e = cs_mk (E_TRAIT, T->intt, 0);
    e->val = cs_compatible (cs_unqual (cs_canon (a)), cs_unqual (cs_canon (b)));
    e->isval = 1;
    return e;
  }
  if (c == 2 && !(same (t, len, "&&") && cs_is (n, "&&") && 0)) {
    struct cs_ex *l, *r;
    l = cs_ex_of (n->kids[0]);
    r = cs_ex_of (n->kids[1]);
    /* (C++: an operator on a class or enum operand: its operator function's call, Q6) */
    if (T->cxx && (cx_op_kind (l) || cx_op_kind (r))) {
      struct cs_ex *ops[2], *x;
      ops[0] = l;
      ops[1] = r;
      x = cx_operator (t, len, ops, 2, 0, n);
      if (x) return x;
      /* (C's own operator, its class operands converted (Q7)) */
      l = ops[0];
      r = ops[1];
    }
    if (T->cxx && len >= 1 && t[len - 1] == '=' && !same (t, len, "==") && !same (t, len, "!=") && !same (t, len, "<=") && !same (t, len, ">=")) cx_ce_write (l, n);
    if (same (t, len, "=")) {
      cx_assigning = 1;
      r = cs_assign_conv (l->t, r);
      cx_assigning = 0;
      return cs_bin ("=", cs_unqual (l->t), l, r);
    }
    if (len >= 2 && t[len - 1] == '=' && !same (t, len, "==") && !same (t, len, "!=") && !same (t, len, "<=") && !same (t, len, ">=")) return cs_cassign (n, l, r);
    {
      static char *ops[] = { "*", "/", "%", "+", "-", "<<", ">>", "<", ">", "<=", ">=", "==", "!=", "&", "^", "|", "&&", "||", ",", 0 };
      char *op = 0;
      long q = 0;
      while (ops[q]) { if (same (t, len, ops[q])) { op = ops[q]; break; } q++; }
      if (!op) cs_fail ("an operator csema does not know", n);
      return cs_binary (op, l, r);
    }
  }
  if (c == 1) return cs_unary (n);
  cs_fail ("an expression csema does not know", n);
  return 0;
}

/* ---- initializers (clang's InitListChecker, its semantic form) ---- */
struct cs_cur { struct node *list; long i; long dpos; struct cs_ex *pend; long pendi; };
static struct node *cs_item_of (struct cs_cur *c) { return c->i < c->list->count ? c->list->kids[c->i] : 0; }
static long cs_ndesig (struct node *it) { return cs_is (it, "designated") ? it->count - 1 : 0; }
static struct node *cs_value_of (struct node *it) { return cs_is (it, "designated") ? it->kids[it->count - 1] : it; }
static void cs_next_item (struct cs_cur *c) { c->i++; c->dpos = 0; }
static struct cs_ex *cs_item_ex (struct cs_cur *c)
{
  if (c->pend && c->pendi == c->i) return c->pend;
  c->pend = cs_ex_of (cs_value_of (cs_item_of (c)));
  c->pendi = c->i;
  return c->pend;
}
static int cs_is_char_array (struct cs_ty *t)
{
  struct cs_ty *c = cs_canon (t);
  int k;
  if (c->k != TY_ARRAY) return 0;
  k = cs_kind (c->to);
  return k == TY_CHAR || k == TY_SCHAR || k == TY_UCHAR || k == T->wchar_k || k == TY_USHORT || k == TY_UINT || k == TY_INT;
}
static int cs_str_of (struct cs_ex *e) { while (e->k == E_UN && same (e->name, e->nlen, "__extension__")) e = e->kid[0]; return e->k == E_STR || e->k == E_PREDEF; }
/* a string literal initializing an array: the array's type, a prvalue (clang's updateStringLiteralType) */
static struct cs_ex *cs_str_into (struct cs_ex *e, struct cs_ty *t)
{
  struct cs_ex *x = e;
  for (;;) { x->t = t; x->lv = 0; if (x->k == E_UN && same (x->name, x->nlen, "__extension__")) x = x->kid[0]; else break; }
  return e;
}
static void cs_fill (struct cs_ty *t, struct cs_ex *il, struct cs_ex **slots, long *nslot, struct cs_cur *c, int mode);
static struct cs_ex *cs_sub_list (struct cs_ty *t, struct cs_ex *old)
{
  if (old && old->k == E_INIT) return old;
  return cs_mk (E_INIT, cs_unqual (t), 0);
}
/* the next item(s) as the initializer of an object of type t */
static struct cs_ex *cs_elem (struct cs_ty *t, struct cs_ex *old, struct cs_cur *c)
{
  struct node *it = cs_item_of (c);
  struct node *v = cs_value_of (it);
  if (c->dpos < cs_ndesig (it)) {
    /* designators left: they go into this subobject */
    struct cs_ex *sub = cs_sub_list (t, old);
    cx_aggr_check (t, it);
    cs_fill (t, sub, 0, 0, c, 2);
    return sub;
  }
  if (cs_is (v, "{}") && v->count >= 0 && !(c->pend && c->pendi == c->i)) {
    struct cs_ex *r = cs_init_braced (t, v);
    cs_next_item (c);
    return r;
  }
  if (cs_is_scalar (t)) {
    struct cs_ex *r = cs_assign_conv (t, cs_item_ex (c));
    cs_next_item (c);
    return r;
  }
  {
    struct cs_ex *e = cs_item_ex (c);
    /* a vector element takes a vector, else its lanes from the items by brace elision, as an array's
       elements (gzip's __m128i in256[4] = {0}: in256[0]'s first lane, not a vector of 0 splatted) */
    if (cs_kind (t) == TY_VECTOR) {
      if (cs_kind (e->t) == TY_VECTOR) { cs_next_item (c); return cs_assign_conv (t, e); }
      {
        struct cs_ex *sub = cs_sub_list (t, old);
        cs_fill (t, sub, 0, 0, c, 0);
        return sub;
      }
    }
    if (cs_is_char_array (t) && cs_str_of (e)) {
      struct cs_ty *ct = cs_canon (t);
      cs_next_item (c);
      return cs_str_into (e, ct->n < 0 ? cs_array_of (ct->to, cs_canon (e->t)->n) : t);
    }
    if (cs_is_rec (t) && cs_is_rec (e->t) && cs_canon (t)->rec == cs_canon (e->t)->rec) { cs_next_item (c); return cs_assign_conv (t, e); }
    {
      struct cs_ex *sub = cs_sub_list (t, old);
      cx_aggr_check (t, it);
      cs_fill (t, sub, 0, 0, c, 0);
      return sub;
    }
  }
}
static long cs_rec_count (struct cs_rec *r)
{
  struct cs_field *f = r->first;
  long n = 0;
  while (f) { if (f->name || f->width < 0) n++; f = f->nxt; }
  return n;
}
/* fill il, an InitListExpr of type t, from the items at c; mode 1 explicit braces, 0 brace elision (stops when full or at a
   designator), 2 one designated cs_item (its designators from c->dpos) */
static void cs_fill (struct cs_ty *t, struct cs_ex *il, struct cs_ex **slots0, long *nslot0, struct cs_cur *c, int mode)
{
  struct cs_ty *ct = cs_canon (t);
  long n = 0, idx = 0, maxn = 0, i;
  struct cs_ex **slots;
  struct cs_field **flds = 0;
  int un = ct->k == TY_UNION, isrec = ct->k == TY_STRUCT || un;
  long long cap = -1;
  if (isrec) {
    struct cs_field *f = ct->rec->first;
    /* (C++, M2 Q18: C++17's aggregate with a base, its base's items first) */
    if (ct->rec->base) cs_fail ("not yet: braces for an object of a class with a base class (C++17's aggregate)", 0);
    n = cs_rec_count (ct->rec);
    flds = alloc ((n + 1) * sizeof (struct cs_field *));
    i = 0;
    while (f) { if (f->name || f->width < 0) flds[i++] = f; f = f->nxt; }
    cap = n;
  } else if (ct->k == TY_ARRAY) cap = ct->n;
  else if (ct->k == TY_VECTOR) cap = ct->n / cs_ty_size (ct->to);
  else cap = 1;
  maxn = il->nk;
  slots = alloc ((maxn + 16) * sizeof (struct cs_ex *));
  {
    long room = maxn + 16;
    i = 0;
    while (i < il->nk) { slots[i] = il->kid[i]; i++; }
    /* (a union's list met again, a later designator into it: its one member back in that member's slot, not the
       first's: xz's .u.range.min = 1, .u.range.max = 4 kept only max, in map's place, min and max of range 0) */
    if (un && il->nk == 1 && il->fd) {
      long j = 0;
      while (j < n && flds[j] != il->fd) j++;
      if (j < n && j > 0) {
        while (j + 1 >= room) { struct cs_ex **m = alloc (room * 2 * sizeof (struct cs_ex *)); long q = 0; while (q < room) { m[q] = slots[q]; q++; } slots = m; room *= 2; }
        i = 0;
        while (i < j) slots[i++] = 0;
        slots[j] = il->kid[0];
        maxn = j + 1;
      }
    }
    if (isrec) idx = 0;
    while (cs_item_of (c)) {
      struct node *it = cs_item_of (c);
      long ndd = cs_ndesig (it);
      struct cs_ty *et;
      if (c->dpos < ndd) {
        struct node *d = it->kids[c->dpos];
        if (mode == 0 && c->dpos == 0) break;
        if (mode == 1 || mode == 2 || c->dpos > 0) {
          if (cs_is (d, ".")) {
            struct cs_field *path[17], *f;
            long np = 0, j;
            if (!isrec) cs_fail ("a designator . of what is not a struct", d);
            f = cs_find_field (ct->rec, d->kids[0]->text, d->kids[0]->len, path, &np);
            if (!f) cs_fail ("no such member to initialize", d->kids[0]);
            if (np > 0) {
              /* an anonymous member's: the designator again in it */
              j = 0;
              while (j < n && flds[j] != path[0]) j++;
              idx = j;
            } else {
              j = 0;
              while (j < n && flds[j] != f) j++;
              idx = j;
              c->dpos++;
            }
          } else if (cs_is (d, "[]") || cs_is (d, "[...]")) {
            long long v = 0, hi;
            struct cs_ex *x = cs_ex_of (d->kids[0]);
            cs_eval (x, &v);
            hi = v;
            if (cs_is (d, "[...]")) { struct cs_ex *y = cs_ex_of (d->kids[1]); cs_eval (y, &hi); }
            idx = v;
            c->dpos++;
            if (hi > v) {
              /* a range: every element the same initializer */
              struct cs_ex *r;
              while (idx >= room) { struct cs_ex **m = alloc (room * 2 * sizeof (struct cs_ex *)); long q = 0; while (q < room) { m[q] = slots[q]; q++; } slots = m; room *= 2; }
              et = ct->to;
              r = cs_elem (et, idx < maxn ? slots[idx] : 0, c);
              while (idx <= hi) {
                while (idx >= room) { struct cs_ex **m = alloc (room * 2 * sizeof (struct cs_ex *)); long q = 0; while (q < room) { m[q] = slots[q]; q++; } slots = m; room *= 2; }
                while (maxn < idx) slots[maxn++] = 0;
                slots[idx] = r;
                if (idx + 1 > maxn) maxn = idx + 1;
                idx++;
              }
              if (mode == 2) break;
              continue;
            }
          }
        }
      } else if (mode == 2) break;
      if (cap >= 0 && idx >= cap) { if (mode == 1) { cs_next_item (c); continue; } break; }
      et = isrec ? flds[idx]->t : ct->k == TY_ARRAY || ct->k == TY_VECTOR ? ct->to : t;
      while (idx >= room) { struct cs_ex **m = alloc (room * 2 * sizeof (struct cs_ex *)); long q = 0; while (q < room) { m[q] = slots[q]; q++; } slots = m; room *= 2; }
      while (maxn < idx) slots[maxn++] = 0;
      if (idx == maxn) slots[maxn++] = 0;
      slots[idx] = cs_elem (et, slots[idx], c);
      /* (a union holds the member designated last) */
      if (un) { long q = 0; while (q < maxn) { if (q != idx) slots[q] = 0; q++; } }
      idx++;
      if (un) { if (mode != 1) break; idx = cap; }
      if (mode == 2) break;
    }
  }
  /* the semantic form: a struct's every field (implicit value inits), a union's one, an array's holes */
  il->nk = 0;
  if (isrec && !un) {
    i = 0;
    while (i < n) { cs_add (il, i < maxn && slots[i] ? slots[i] : cs_mk (E_IVI, flds[i]->t, 0)); i++; }
  } else if (un) {
    i = 0;
    while (i < maxn && !slots[i]) i++;
    if (i < maxn) cs_add (il, slots[i]);
    if (i < maxn && i > 0) il->fd = flds[i];
  } else {
    struct cs_ex *filler = 0;
    i = 0;
    while (i < maxn) {
      if (!slots[i]) { if (!filler) filler = cs_mk (E_IVI, ct->k == TY_ARRAY || ct->k == TY_VECTOR ? ct->to : t, 0); cs_add (il, filler); }
      else cs_add (il, slots[i]);
      i++;
    }
    if (ct->k == TY_ARRAY && ct->n < 0) il->t = cs_array_of (ct->to, maxn);
  }
}
static struct cs_ex *cs_init_braced (struct cs_ty *t, struct node *list)
{
  struct cs_ex *il = cs_mk (E_INIT, cs_unqual (t), 0);
  struct cs_cur c;
  c.list = list; c.i = 0; c.dpos = 0; c.pend = 0; c.pendi = -1;
  /* (C++, Q15: a class with a field that is not public is no aggregate) */
  if (list->count > 0) cx_aggr_check (t, list);
  if (cs_is_scalar (t) && list->count > 0) {
    struct node *v = cs_value_of (list->kids[0]);
    if (cs_is (v, "{}")) cs_add (il, cs_init_braced (t, v));
    else cs_add (il, cs_assign_conv (t, cs_ex_of (v)));
    return il;
  }
  if (cs_is_char_array (t) && list->count == 1 && !cs_is (list->kids[0], "designated") && !cs_is (list->kids[0], "{}")) {
    struct cs_ex *e = cs_item_ex (&c);
    if (cs_str_of (e)) {
      struct cs_ty *ct = cs_canon (t);
      if (ct->n < 0) il->t = cs_canon (e->t)->k == TY_ARRAY ? cs_array_of (ct->to, cs_canon (e->t)->n) : t;
      cs_add (il, cs_str_into (e, il->t));
      return il;
    }
  }
  cs_fill (t, il, 0, 0, &c, 1);
  return il;
}
/* an object's initializer: the expression converted, a string into its array, or the list */
static struct cs_ex *cs_init_of (struct cs_ty *t, struct node *v, struct cs_ty **done)
{
  struct cs_ex *e;
  *done = t;
  if (cs_is (v, "{}")) { e = cs_init_braced (t, v); *done = cs_canon (t)->k == TY_ARRAY && cs_canon (t)->n < 0 ? e->t : t; return e; }
  e = cs_ex_of (v);
  if (cs_is_char_array (t) && cs_str_of (e)) {
    struct cs_ty *ct = cs_canon (t);
    if (ct->n < 0) *done = cs_array_of (ct->to, cs_canon (e->t)->n);
    return cs_str_into (e, *done);
  }
  if (cs_canon (t)->k == TY_ARRAY) return e;
  return cs_assign_conv (t, e);
}
