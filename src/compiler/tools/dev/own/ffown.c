/* Copyright (C) 2026 Nico Verrijdt
   This file is part of ttp. It is free software: you can redistribute it
   and/or modify it under the terms of the GNU General Public License as
   published by the Free Software Foundation, version 3 of the License.
   It comes with no warranty. See the file LICENSE for the full text.  */

/* ffown.c: dev source of tools/ffown.ff, gen/ffown.pl in ff: the log of
   auto free (the user's own design, an ff alternative to Rust's borrow
   checker: not reference counting but logging over the tree). The same
   tree, messages and status as the Perl, which stays as a cross-check
   (tools-check, own-glibc-tool); each sub of the Perl is a function here
   of its name, a closure of it a walk of its own.

     ffown [-c | -u] [-s shared.ff.txt] [-I tree]... tree [out]

   The shared page is shared.ff.txt in the folder it runs in unless -s
   names one (the Perl's is the one beside gen/); out is written in place,
   not through a rename (the runtime has none: the tree is all read
   first). The tree as fftree.ff has it, read, hashed and written by the
   page's shim (own/shim.ff.txt; the dev build's shim.c); on s2ff's lib.c,
   copied from tools/dev/s2ff. */

/* the tree as fftree.ff has it (its node, the type the shim's functions take) */
struct node { unsigned char hash[32]; long count; long room; struct node **kids; long len; unsigned char *text; };
/* the page's own runtime (own/shim.ff.txt; the dev build's shim.c) */
struct node *ow_read_txt (unsigned char *p, long n, char *name);
struct node *ow_read_ff (unsigned char *p, long n);
void ow_hash (struct node *n);
void ow_write (struct node *root, char *path, long txt);

#include "lib.c"

/* ---- the words */
static char *binop_w[] = { "=", "+=", "-=", "*=", "/=", "%=", "&=", "|=", "^=", "<<=", ">>=", "?", "||", "&&", "|", "^", "&", "==", "!=", "<", ">", "<=", ">=", "<<", ">>", "+", "-", "*", "/", "%", 0 };
static char *assign_w[] = { "=", "+=", "-=", "*=", "/=", "%=", "&=", "|=", "^=", "<<=", ">>=", 0 };
static char *post_w[] = { "++", "--", 0 };
static char *pre_w[] = { "-", "!", "~", "++", "--", 0 };
static char *typew_w[] = { "void", "char", "short", "int", "long", "i8", "i16", "i32", "i64", "i128", "u8", "u16", "u32", "u64", "u128", "float", "double", "float16", "bfloat16", "float128", "va_list", "type", "auto", "long double", "fs", 0 };
static char *attrl_w[] = { "thread local", "weak", "constructor", "destructor", "base pcs", "avx", "avx512", "packed", 0 };
static char *attrn_w[] = { "align", "cleanup", "section", "alias", "with", 0 };
static char *keyw_w[] = { "if", "else", "else if", "while", "for", "do while", "switch", "case", "default", "return", "goto",
  "break", "continue", ":", "cast", "sizeof", "alignof", "array", "vector", "comment", "line", "license",
  "va_start", "va_arg", "va_end", "va_copy", "compile time", "emit", "fail", "number", "items", "weak", "real", "imag", "U", "L", "UL", "LL", "ULL", ".", 0 };
static char *loop_w[] = { "while", "for", "do while", 0 };
static char *alloc_w[] = { "malloc", "calloc", "realloc", "strdup", "strndup", "aligned_alloc", 0 };
static struct hash *BINOP, *ASSIGN, *POST, *PRE, *TYPEW, *ATTRL, *ATTRN, *KEYW, *LOOPW, *ALLOCW, *BORROW;
/* the C words * pointer and & address, made at the start (lib.c's w_ptr, w_addr: as literals they would
   be nodes of those words on the page, and c2ff then takes the whole page as in the words of now) */
static char *W_PTR, *W_ADDR;
static struct hash *set_of (char **w)
{
  struct hash *h = h_new ();
  long i = 0;
  while (w[i]) { h_set (h, s_of (w[i]), 1); i++; }
  return h;
}

/* ---- nodes */
static struct str ow_key;
static struct str *key (struct node *n) { ow_key.p = n->text; ow_key.n = n->len; return &ow_key; }
static int in_set (struct hash *h, struct node *n) { return h_find (h, key (n)) != 0; }
static int leaf (struct node *n) { return n->count == 0; }
static int is (struct node *n, char *c) { long l = slen (c); return n->len == l && msame (n->text, (unsigned char *) c, l); }
static int is_s (struct node *n, struct str *s) { return n->len == s->n && msame (n->text, s->p, s->n); }
static struct str *ctext (struct node *n) { return s_new (n->text, n->len); }
static int starts (struct node *n, char *c) { long l = slen (c); return n->len >= l && msame (n->text, (unsigned char *) c, l); }
static int ends (struct node *n, char *c) { long l = slen (c); return n->len >= l && msame (n->text + n->len - l, (unsigned char *) c, l); }
/* /^.+:$/ (its name: declname) */
static int colon_end (struct node *n)
{
  long i;
  if (n->len < 2 || n->text[n->len - 1] != ':') return 0;
  for (i = 0; i < n->len - 1; i++) if (n->text[i] == '\n') return 0;
  return 1;
}
static struct str *declname (struct node *n) { return s_new (n->text, n->len - 1); }
static int isdecl (struct node *n) { return colon_end (n) && !leaf (n); }
static int is_layer (struct node *n)
{
  long i;
  if (n->len < 2 || n->text[n->len - 1] != ':') return 0;
  for (i = 0; i < n->len - 1; i++) if (!is_digit (n->text[i])) return 0;
  return 1;
}
static struct node *mkn (unsigned char *p, long n)
{
  struct node *x = alloc (sizeof (struct node));
  x->text = alloc (n + 1);
  mcopy (x->text, p, n);
  x->len = n;
  return x;
}
static struct node *mkc (char *c) { return mkn ((unsigned char *) c, slen (c)); }
static struct node *mks (struct str *s) { return mkn (s->p, s->n); }
static void kid_add (struct node *n, struct node *k)
{
  if (n->count >= n->room) {
    long r = n->count * 2 + 4, i;
    struct node **x = alloc (r * sizeof (struct node *));
    for (i = 0; i < n->count; i++) x[i] = n->kids[i];
    n->kids = x;
    n->room = r;
  }
  n->kids[n->count] = k;
  n->count++;
}
static void kid_ins (struct node *n, long at, struct node *k)
{
  long i;
  kid_add (n, k);
  for (i = n->count - 1; i > at; i--) n->kids[i] = n->kids[i - 1];
  n->kids[at] = k;
}
static void kid_del (struct node *n, long at)
{
  long i;
  for (i = at; i + 1 < n->count; i++) n->kids[i] = n->kids[i + 1];
  n->count--;
}
/* a node and its children's contents (node ($c, map { node ($_->{content}) } ...)) */
static struct node *copy2 (struct node *x)
{
  struct node *c = mkn (x->text, x->len);
  long i;
  for (i = 0; i < x->count; i++) kid_add (c, mkn (x->kids[i]->text, x->kids[i]->len));
  return c;
}
/* FF::kids: the children through the layers 0: 1: */
static void kids_into (struct node *n, struct vec *v, long depth)
{
  long i;
  if (depth > 64) { struct str *m = s_of ("ff: layers nested too deep in "); s_add (m, n->text, n->len); s_cat (m, "\n"); die_s (m); }
  for (i = 0; i < n->count; i++) {
    if (is_layer (n->kids[i])) kids_into (n->kids[i], v, depth + 1);
    else v_push (v, n->kids[i]);
  }
}
static struct vec *kids_of (struct node *n) { struct vec *v = v_new (); kids_into (n, v, 0); return v; }

/* ---- maps of nodes (refaddr) */
struct pm { void **k; void **v; long n, cap; };
static struct pm *pm_new (void)
{
  struct pm *m = alloc (sizeof (struct pm));
  m->cap = 16;
  m->k = alloc (m->cap * sizeof (void *));
  m->v = alloc (m->cap * sizeof (void *));
  return m;
}
static long pm_slot (struct pm *m, void *x)
{
  unsigned long h = (unsigned long) x;
  long i;
  h = (h >> 4) * 2654435761UL;
  i = (long) (h % (unsigned long) m->cap);
  while (m->k[i] && m->k[i] != x) { i++; if (i == m->cap) i = 0; }
  return i;
}
static void pm_set (struct pm *m, void *x, void *v)
{
  long i;
  if ((m->n + 1) * 2 > m->cap) {
    void **ok = m->k, **ov = m->v;
    long oc = m->cap;
    m->cap = oc * 4;
    m->k = alloc (m->cap * sizeof (void *));
    m->v = alloc (m->cap * sizeof (void *));
    for (i = 0; i < oc; i++) if (ok[i]) { long j = pm_slot (m, ok[i]); m->k[j] = ok[i]; m->v[j] = ov[i]; }
  }
  i = pm_slot (m, x);
  if (!m->k[i]) { m->k[i] = x; m->n++; }
  m->v[i] = v;
}
static void *pm_get (struct pm *m, void *x) { long i = pm_slot (m, x); return m->k[i] ? m->v[i] : 0; }
static int pm_has (struct pm *m, void *x) { return m->k[pm_slot (m, x)] != 0; }
static void pm_put (struct pm *m, void *x) { pm_set (m, x, x); }

/* ---- the run's state */
static int check, undoonly;
static char *in_path, *out_path;
static struct vec *incs, *progfns, *warns, *lists;
static struct hash *fnmap, *typenames, *fnptrtype, *fields, *asmfn, *summ, *reached, *retown, *ccount, *owned;
static struct pm *fnof, *parent, *oldfree, *locals, *entries;

/* ---- types */
static int attr_at (struct node *x) { return (in_set (ATTRL, x) && leaf (x)) || (in_set (ATTRN, x) && !leaf (x)); }
static int istypeword (struct node *x)
{
  if (!leaf (x)) return is (x, "array") || is (x, "vector");
  return in_set (TYPEW, x) || in_set (typenames, x) || ends (x, "fract") || ends (x, "accum") || starts (x, "complex ");
}
/* the type run of n's children from 0 (attributes skipped first): s, e */
static void typerun (struct node *n, long *s, long *e)
{
  long i = 0;
  struct node **k = n->kids;
  while (i < n->count && attr_at (k[i])) i++;
  *s = i;
  /* (a leaf before * pointer is a type, of another page's too) */
  while (i < n->count && (istypeword (k[i]) || (leaf (k[i]) && i + 1 < n->count && is (k[i + 1], W_PTR) && leaf (k[i + 1])))) i++;
  *e = i;
}
static int ispointer (struct node *n, long s, long e)
{
  long i;
  for (i = s; i < e; i++) if (is (n->kids[i], W_PTR)) return 1;
  return 0;
}
static int isdecl_typed (struct node *n) { long s, e; typerun (n, &s, &e); return e > s; }
static struct vec *contents (struct node **k, long s, long e)
{
  struct vec *v = v_new ();
  long i;
  for (i = s; i < e; i++) v_push (v, ctext (k[i]));
  return v;
}

/* a function's parts: its return type's nodes (ts, te), its parameters (names, declarations), its first statement */
struct fpart { long ts, te, start; struct vec *pn, *pd; };
static void fparts (struct node *f, struct fpart *fpt)
{
  long i;
  typerun (f, &fpt->ts, &fpt->te);
  fpt->pn = v_new ();
  fpt->pd = v_new ();
  i = fpt->te;
  while (i < f->count) {
    struct node *d = f->kids[i];
    long s, e;
    if (is (d, "...") && leaf (d)) { i++; continue; }
    if (!isdecl (d)) break;
    typerun (d, &s, &e);
    if (!(e == d->count && e > s)) break;
    v_push (fpt->pn, declname (d));
    v_push (fpt->pd, d);
    i++;
  }
  fpt->start = i;
}

/* ---- items: runs of siblings the operators join */
#define ITMAX 1024
struct its { long a[ITMAX], b[ITMAX]; long n; };
static void itemsof (struct node *l, long from, struct its *it)
{
  long i;
  struct node **k = l->kids;
  it->n = 0;
  for (i = from; i < l->count; i++) {
    struct node *n = k[i], *p;
    int join = 0;
    if (it->n) {
      p = k[i - 1];
      if (leaf (n) && (in_set (BINOP, n) || is (n, ":")) && !(in_set (PRE, n) && in_set (BINOP, p) && leaf (p))) join = 1;
      if (leaf (n) && in_set (POST, n) && !(in_set (PRE, n) && i == it->a[it->n - 1])) join = 1;
      if (leaf (p) && (in_set (BINOP, p) || is (p, ":") || is (p, "?"))) join = 1;
      if (is (p, "cast") && !leaf (p)) join = 1;
      if (leaf (p) && in_set (PRE, p) && i - 1 == it->a[it->n - 1]) join = 1;
      if ((is (n, "else") || is (n, "else if")) && is (k[it->a[it->n - 1]], "if")) join = 1;
    }
    if (join) it->b[it->n - 1] = i;
    else {
      if (it->n == ITMAX) die_c ("ffown: a list of more items than it holds\n");
      it->a[it->n] = i; it->b[it->n] = i; it->n++;
    }
  }
}

/* where the statements of a node start, if it holds a list of them (-1: it does not) */
static long body_start (struct node *n, struct node *fnnode)
{
  struct its it;
  if (fnnode && n == fnnode) { struct fpart fpt; fparts (n, &fpt); return fpt.start; }
  if (is (n, "if") || is (n, "while") || is (n, "else if") || is (n, "case") || is (n, "switch")) {
    itemsof (n, 0, &it);
    return it.n ? it.b[0] + 1 : 0;
  }
  if (is (n, "for")) { itemsof (n, 0, &it); return it.n >= 3 ? it.b[2] + 1 : n->count; }
  if (is (n, "else") || is (n, ":") || is (n, "do while") || is (n, "default")) return 0;
  if (colon_end (n) && !isdecl_typed (n)) return 0;    /* a label */
  return -1;
}
static long body0 (struct node *n) { long s = body_start (n, 0); return s < 0 ? 0 : s; }

/* ---- the tree's parents */
static void parents (struct node *n)
{
  long i;
  for (i = 0; i < n->count; i++) { pm_set (parent, n->kids[i], n); parents (n->kids[i]); }
}
static struct node *par (struct node *n) { return pm_get (parent, n); }
static int within (struct node *x, struct node *top)
{
  while (x) { if (x == top) return 1; x = par (x); }
  return 0;
}
static long index_in (struct node *p, struct node *n)
{
  long i;
  for (i = 0; i < p->count; i++) if (p->kids[i] == n) return i;
  return -1;
}

/* ---- the trees read */
static struct node *load (char *f)
{
  struct str *t = read_all (f);
  long l = slen (f);
  if (!t) {
    long fd = s2_open (f), e = fd < 0 ? -fd : 2;
    struct str *m = s_of ("ffown: cannot open ");
    s_cat (m, f); s_cat (m, ": "); s_cat (m, strerror_of (e)); s_cat (m, "\n");
    die_status = (int) e;
    die_s (m);
  }
  if (l >= 4 && msame ((unsigned char *) f + l - 4, (unsigned char *) ".txt", 4)) return ow_read_txt (t->p, t->n, f);
  return ow_read_ff (t->p, t->n);
}

/* ---- the old run's work out first: its headers, frees and temporaries */
static struct node *pathnode (struct node *l, struct node *p)
{
  struct node *n = l;
  while (p) {
    long off = n->count && is (n->kids[0], "header:") ? 1 : 0, i, v = 0;
    if (!p->len) return 0;
    for (i = 0; i < p->len; i++) {
      if (!is_digit (p->text[i])) return 0;
      if (v < 100000) v = v * 10 + p->text[i] - '0';
    }
    if (v > n->count - off - 1) return 0;
    n = n->kids[v + off];
    p = p->count ? p->kids[0] : 0;
  }
  return n;
}
static void undo (struct node *n)
{
  long i, j, q, r, w;
  if (n->count && is (n->kids[0], "header:")) {
    struct node *h = n->kids[0];
    kid_del (n, 0);
    for (i = 0; i < h->count; i++) {
      struct node *u = h->kids[i];
      if (!is (u, "uses:")) continue;
      for (j = 0; j < u->count; j++) {
        struct node *e = u->kids[j];
        struct vec *vs = v_new ();
        v_push (vs, e);
        for (q = 0; q < e->count; q++) if (is (e->kids[q], "value:")) v_push (vs, e->kids[q]);
        for (q = 0; q < vs->n; q++) {
          struct node *v = vs->v[q];
          for (r = 0; r < v->count; r++) {
            struct node *fr = v->kids[r];
            if (!is (fr, "free:")) continue;
            for (w = 0; w < fr->count; w++) {
              struct node *x = pathnode (n, fr->kids[w]);
              if (x && is (x, "free")) pm_put (oldfree, x);
            }
          }
        }
      }
    }
  }
  for (i = 0; i < n->count; i++) undo (n->kids[i]);
}
static void unfree (struct node *n)
{
  long i, w = 0;
  for (i = 0; i < n->count; i++) if (!pm_has (oldfree, n->kids[i])) { n->kids[w] = n->kids[i]; w++; }
  n->count = w;
  /* returned value: / T / expr, then (frees gone) return / returned value: back to return / expr */
  for (i = 0; i < n->count - 1; i++) {
    struct node *a = n->kids[i], *b = n->kids[i + 1], *r;
    long s, e, j;
    if (!(is (a, "returned value:") && is (b, "return") && b->count == 1 && is (b->kids[0], "returned value"))) continue;
    typerun (a, &s, &e);
    r = mkc ("return");
    for (j = e; j < a->count; j++) kid_add (r, a->kids[j]);
    n->kids[i] = r;
    kid_del (n, i + 1);
  }
  for (i = 0; i < n->count; i++) unfree (n->kids[i]);
}
static void output (struct node *root)
{
  long l = slen (out_path);
  ow_write (root, out_path, l >= 4 && msame ((unsigned char *) out_path + l - 4, (unsigned char *) ".txt", 4));
}

/* ---- the definitions of a page, through its groups and layers */
static void scan (struct node *n, int prog)
{
  struct vec *ks = kids_of (n);
  long x;
  for (x = 0; x < ks->n; x++) {
    struct node *d = ks->v[x], *f;
    struct str *name;
    long i = 0, j, nondef = 0, def = 0;
    if (!colon_end (d) || !d->count) continue;
    name = declname (d);
    while (i < d->count && attr_at (d->kids[i])) i++;
    if (i >= d->count) continue;
    f = d->kids[i];
    if (is (f, "struct") || is (f, "union")) {
      h_set (typenames, name, 1);
      for (j = i + 1; j < d->count; j++) if (colon_end (d->kids[j])) h_set (fields, declname (d->kids[j]), 1);
      continue;
    }
    if (is (f, "enum")) { h_set (typenames, name, 1); continue; }
    if (is (f, "function")) { h_set (typenames, name, 1); h_set (fnptrtype, name, 1); continue; }
    if (is (f, "asm")) { h_set (asmfn, name, 1); continue; }
    for (j = 0; j < d->count; j++) {
      struct node *k = d->kids[j];
      if (!(colon_end (k) && k->count) && !is (k, "comment") && !is (k, "license")) nondef = 1;
      if (colon_end (k)) def = 1;
    }
    if (!nondef && def) { scan (d, prog); continue; }    /* a group, or a layer 0: */
    if (!(in_set (TYPEW, f) || is (f, "array") || is (f, "vector") || ends (f, "fract") || ends (f, "accum") || starts (f, "complex "))) continue;
    if (!h_find (fnmap, name)) h_setp (fnmap, name, d);
    pm_set (fnof, d, name);
    if (prog) v_push (progfns, name);
  }
}
/* types first (a struct may be named after its use), then the functions */
static void types_of (struct node *n)
{
  struct vec *ks = kids_of (n);
  long x;
  for (x = 0; x < ks->n; x++) {
    struct node *d = ks->v[x], *c;
    if (!colon_end (d) || !d->count) continue;
    c = d->kids[0];
    if (is (c, "struct") || is (c, "union") || is (c, "enum") || is (c, "function")) h_set (typenames, declname (d), 1);
  }
}

/* ---- the locals of a function */
static void loc_walk (struct node *n, struct node *f, struct hash *l)
{
  long i;
  if (n != f && isdecl (n) && isdecl_typed (n)) { struct str *q = declname (n); if (!h_find (l, q)) h_setp (l, q, n); }
  for (i = 0; i < n->count; i++) loc_walk (n->kids[i], f, l);
}
static struct hash *fnlocals (struct node *f)
{
  struct hash *l = pm_get (locals, f);
  struct fpart fpt;
  long i;
  if (l) return l;
  l = h_new ();
  fparts (f, &fpt);
  for (i = 0; i < fpt.pn->n; i++) h_setp (l, fpt.pn->v[i], fpt.pd->v[i]);
  loc_walk (f, f, l);
  pm_set (locals, f, l);
  return l;
}
static struct node *loc_get (struct hash *l, struct node *n) { struct hent *e = h_find (l, key (n)); return e ? e->pv : 0; }

/* a node standing for a value, through a cast before it or a : around it: the leaf it is, if a name */
static struct node *sole (struct node **v, long n)
{
  if (n == 2 && is (v[0], "cast") && !leaf (v[0])) { v = v + 1; n = 1; }
  if (n != 1) return 0;
  if (is (v[0], ":") && v[0]->count) return sole (v[0]->kids, v[0]->count);
  return leaf (v[0]) ? v[0] : 0;
}

/* ---- the uses of one block */
#define T_UNKNOWN 1
#define T_RETURN 2
#define T_STORE 3
#define T_REALLOC 4
#define T_CHAIN 5
#define T_THROUGH 6
#define T_FREE 7
/* where it goes: the use (n); unknown's what, a chain's callee, a summary's store's name (what);
   a store's left side (lhs); realloc's call, a chain's call (call); a chain's parameter (pname),
   its callee's kind (sub); a summary's store: the fields (path), the parameter's index (qi, -1: none) */
struct to { long kind; struct node *n; struct str *what; struct node **lhs; long nlhs; struct node *call; struct str *pname; struct to *sub; struct vec *path; long qi; };
struct mv { struct node *n; struct str *op; struct node **rhs; long nrhs; };
struct olog { struct vec *names, *types, *uses, *to, *hand, *moved; struct str *origin, *name; };
struct trk { struct node *f, *l; struct olog *g; struct hash *loc; };

/* a store's first left node (an empty one when the item starts with its =) */
static struct node *lhs0 (struct to *t) { return t->nlhs ? t->lhs[0] : mkc (""); }
static struct to *to_new (long kind, struct node *n) { struct to *t = alloc (sizeof (struct to)); t->kind = kind; t->n = n; t->qi = -1; return t; }
static int names_has (struct olog *g, unsigned char *p, long n)
{
  long i;
  for (i = 0; i < g->names->n; i++) { struct str *s = g->names->v[i]; if (s->n == n && msame (s->p, p, n)) return 1; }
  return 0;
}
static int nhas (struct olog *g, struct node *x) { return names_has (g, x->text, x->len); }
static struct node **slice (struct node **k, long a, long b)   /* k[a .. b-1], copied */
{
  struct node **x = alloc ((b - a + 1) * sizeof (struct node *));
  long i;
  for (i = a; i < b; i++) x[i - a] = k[i];
  return x;
}
static int any_name (struct olog *g, struct node *n)   /* walk: a node of one of its names */
{
  long i;
  if (nhas (g, n)) return 1;
  for (i = 0; i < n->count; i++) if (any_name (g, n->kids[i])) return 1;
  return 0;
}

struct fsum;
static struct fsum *summary (struct str *fname);

/* the names first: q: / T / (a cast of) p, q / = / p, q: / T / borrower / p (a result that points into it) */
static void tr_names (struct olog *g, struct node *n, long *more)
{
  long i;
  if (isdecl (n) && !names_has (g, n->text, n->len - 1)) {
    long s, e;
    typerun (n, &s, &e);
    if (e > s && ispointer (n, s, e)) {
      struct node **v = n->kids + e, *x;
      long nv = n->count - e, hit;
      x = sole (v, nv);
      hit = x && nhas (g, x);
      if (!hit && nv == 1 && !leaf (v[0]) && in_set (BORROW, v[0]))
        for (i = 0; i < v[0]->count; i++) if (leaf (v[0]->kids[i]) && nhas (g, v[0]->kids[i])) hit = 1;
      if (!hit && nv > 1) {    /* p / + / n, p / i / & address: a place in it */
        for (i = 0; i < nv; i++) if (nhas (g, v[i]) && leaf (v[i])) hit = 1;
        if (!hit) for (i = 0; i < nv; i++) if (!leaf (v[i]) && nhas (g, v[i])) hit = 1;
      }
      if (hit) { v_push (g->names, declname (n)); *more = 1; v_push (g->types, contents (n->kids, s, e)); }
    }
  }
  for (i = 0; i < n->count; i++) tr_names (g, n->kids[i], more);
}

struct psum { struct str *name; struct vec *to; struct olog *g; };
struct fsum { struct psum **p; long n; };

/* every node naming it, and what it does there */
static void use_at (struct trk *T, struct node *n)
{
  struct olog *g = T->g;
  struct node *p, *unit, *up, *after;
  struct node **uk;
  struct its it;
  long ui, ufirst, j, isd, nuk, ai;
  struct to *t;
  if (!nhas (g, n)) return;
  p = par (n);
  if (!p) return;
  /* a field of that name, not the pointer */
  if (in_set (fields, n) && p != T->l && !in_set (KEYW, p) && !in_set (BINOP, p) && loc_get (T->loc, p) && index_in (p, n) > 0) return;
  if (is (p, "sizeof") || is (p, "alignof") || is (p, "cast")) return;
  v_push (g->uses, n);
  if (!leaf (n)) return;    /* p / i, p / field: a read through it */
  /* a cast before it, a : around it: the value is the unit */
  unit = n; up = p;
  while (is (up, ":") && up->count == 1 && par (up)) { unit = up; up = par (up); }
  uk = up->kids; nuk = up->count;
  ui = index_in (up, unit);
  ufirst = ui > 0 && is (uk[ui - 1], "cast") && !leaf (uk[ui - 1]) ? ui - 1 : ui;
  if (ufirst != ui) v_push (g->types, contents (uk[ufirst]->kids, 0, uk[ufirst]->count));
  after = ui < nuk - 1 ? uk[ui + 1] : 0;
  /* its address: whoever gets it can change it */
  if (after && is (after, W_ADDR) && leaf (after)) { t = to_new (T_UNKNOWN, n); t->what = w_addr (); v_push (g->to, t); return; }
  /* returned */
  if (is (up, "return") && sole (uk, nuk)) { v_push (g->to, to_new (T_RETURN, n)); return; }
  /* an item of a list: an assignment? */
  isd = up != T->l && !pm_has (fnof, up) && isdecl (up) && isdecl_typed (up);
  if (!isd) {
    itemsof (up, 0, &it);
    for (j = 0; j < it.n; j++) {
      long a = it.a[j], b = it.b[j], e = -1, q;
      if (!(ufirst >= a && ui <= b)) continue;
      for (q = a; q <= b; q++) if (in_set (ASSIGN, uk[q]) && leaf (uk[q])) { e = q; break; }
      if (e >= 0) {
        if (ui > e) {
          /* p is the value stored */
          if (ufirst == e + 1 && ui == b) {
            struct node *x = sole (uk + a, e - a);
            if (x && leaf (x) && loc_get (T->loc, x) && is (uk[e], "=")) {
              if (!nhas (g, x)) v_push (g->names, ctext (x));
              return;
            }
            t = to_new (T_STORE, n); t->lhs = slice (uk, a, e); t->nlhs = e - a;
            v_push (g->to, t);
            return;
          }
        } else if (ui < e && ufirst == a && ui == e - 1 && is_s (n, g->name)) {
          /* p itself written: moved (p += n), or given another value */
          struct mv *m2 = alloc (sizeof (struct mv));
          m2->n = n; m2->op = ctext (uk[e]); m2->rhs = slice (uk, e + 1, b + 1); m2->nrhs = b - e;
          v_push (g->moved, m2);
          return;
        }
      } else if (after && (is (after, "++") || is (after, "--")) && is_s (n, g->name) && leaf (after)) {
        struct mv *m2 = alloc (sizeof (struct mv));
        m2->n = n; m2->op = ctext (after);
        v_push (g->moved, m2);
        return;
      } else if (ui > 0 && (is (uk[ui - 1], "++") || is (uk[ui - 1], "--")) && ui - 1 == a && is_s (n, g->name)) {
        struct mv *m2 = alloc (sizeof (struct mv));
        m2->n = n; m2->op = ctext (uk[ui - 1]);
        v_push (g->moved, m2);
        return;
      }
    }
  } else {
    /* a declaration's item: q: / T / p with q not a pointer: kept in q */
    long s, e;
    typerun (up, &s, &e);
    if (ufirst == e && ui == nuk - 1 && !ispointer (up, s, e)) {
      t = to_new (T_STORE, n); t->lhs = alloc (sizeof (struct node *)); t->lhs[0] = mks (declname (up)); t->nlhs = 1;
      v_push (g->to, t);
    }
    return;
  }
  /* an item of a compound literal (: / T / items): kept in that value, which goes where this tool does not follow */
  if (is (up, ":") && up != T->l) {
    long cst, cen;
    typerun (up, &cst, &cen);
    if (cen > cst && ufirst >= cen) { t = to_new (T_UNKNOWN, n); t->what = s_of ("a compound literal"); v_push (g->to, t); return; }
  }
  /* an argument of a call */
  if (up == T->l || in_set (KEYW, up) || in_set (BINOP, up) || isd) return;
  if (is (up, "syscall")) return;
  if (h_find (T->loc, key (up))) {
    /* a path (an index) or a call through a function pointer */
    struct node *d = loc_get (T->loc, up);
    long q, fpt = 0;
    if (d) for (q = 0; q < d->count; q++) if (in_set (fnptrtype, d->kids[q])) fpt = 1;
    if (fpt) { t = to_new (T_UNKNOWN, n); t->what = ctext (up); v_push (g->to, t); }
    return;
  }
  itemsof (up, 0, &it);
  ai = -1;
  for (j = 0; j < it.n; j++) if (ufirst >= it.a[j] && ui <= it.b[j]) { ai = j; break; }
  if (ai < 0) return;
  if (!(it.a[ai] == ufirst && it.b[ai] == ui)) return;
  if (is (up, "free")) { v_push (g->hand, up); return; }
  if (ai == 0 && (is (up, "realloc with auto free") || is (up, "realloc"))) { t = to_new (T_REALLOC, n); t->call = up; v_push (g->to, t); return; }
  if (in_set (BORROW, up)) return;
  if (h_find (fnmap, key (up))) {
    struct str *uc = ctext (up);
    struct fsum *s;
    struct psum *ps;
    if (!(g->origin && s_is (g->origin, "x"))) h_set (reached, uc, 1);
    s = summary (uc);
    if (ai >= s->n || !s->p[ai]) return;
    ps = s->p[ai];
    for (j = 0; j < ps->to->n; j++) {
      struct to *k = ps->to->v[j];
      t = to_new (k->kind == T_RETURN ? T_THROUGH : T_CHAIN, n);
      t->what = uc; t->pname = ps->name; t->call = up;
      if (k->kind != T_RETURN) t->sub = k;
      v_push (g->to, t);
    }
    return;
  }
  t = to_new (T_UNKNOWN, n); t->what = ctext (up); v_push (g->to, t);
}
static void tr_uses (struct trk *T, struct node *n)
{
  long i;
  use_at (T, n);
  for (i = 0; i < n->count; i++) tr_uses (T, n->kids[i]);
}
/* A log: the names, the uses (nodes), types, where it goes (to), hand-written frees.
   track (function, list, first item index, name, origin, declared type) */
static struct olog *track (struct node *f, struct node *l, long from, struct str *name, struct str *origin, struct vec *ty0)
{
  struct olog *g = alloc (sizeof (struct olog));
  struct trk T;
  long more = 1, i;
  g->names = v_new (); g->types = v_new (); g->uses = v_new (); g->to = v_new (); g->hand = v_new (); g->moved = v_new ();
  g->origin = origin; g->name = name;
  v_push (g->names, name);
  if (ty0 && ty0->n) v_push (g->types, ty0);
  T.f = f; T.l = l; T.g = g; T.loc = fnlocals (f);
  while (more) {
    more = 0;
    for (i = from; i < l->count; i++) tr_names (g, l->kids[i], &more);
  }
  for (i = from; i < l->count; i++) tr_uses (&T, l->kids[i]);
  return g;
}

/* a free of the parameter, or of another name of it, that is also given a value of its own in the
   function (w_addword's word = strdup, getcwd's dir = malloc): of that block, on its path (not counted) */
static void own_walk (struct node *n, struct node *x, struct olog *g, long *ownd)
{
  long j;
  for (j = 0; j + 2 < n->count; j++) {
    struct node **kk = n->kids, *r;
    if (!(leaf (kk[j]) && kk[j]->len == x->len && msame (kk[j]->text, x->text, x->len) && is (kk[j + 1], "=") && leaf (kk[j + 1]))) continue;
    r = kk[j + 2];
    if (!(leaf (r) && nhas (g, r))) *ownd = 1;
  }
  for (j = 0; j < n->count; j++) own_walk (n->kids[j], x, g, ownd);
}
static long param_index (struct fpart *fpt, struct node *x)
{
  long i;
  for (i = 0; i < fpt->pn->n; i++) if (x && is_s (x, fpt->pn->v[i])) return i;
  return -1;
}
/* What a function does with each pointer parameter: borrow (nothing), return,
   store into a parameter's field (qi: that parameter's index, path: the fields),
   store elsewhere, pass on to unknown. */
static struct fsum *summary (struct str *fname)
{
  struct hent *he = h_find (summ, fname);
  struct fsum *sm0;
  struct node *f;
  struct fpart fpt;
  struct psum **ps;
  long pi, i;
  if (he) return he->pv;
  sm0 = alloc (sizeof (struct fsum));
  h_setp (summ, fname, sm0);
  f = h_pv (fnmap, fname);
  fparts (f, &fpt);
  ps = alloc ((fpt.pn->n + 1) * sizeof (struct psum *));
  for (pi = 0; pi < fpt.pn->n; pi++) {
    struct node *pd = fpt.pd->v[pi];
    struct olog *g;
    struct vec *tov;
    long a, b, nhand = 0;
    typerun (pd, &a, &b);
    if (!ispointer (pd, a, b)) continue;
    g = track (f, f, fpt.start, fpt.pn->v[pi], s_of ("parameter"), contents (pd->kids, a, b));
    tov = v_new ();
    for (i = 0; i < g->to->n; i++) {
      struct to *t = g->to->v[i], *k;
      if (t->kind == T_STORE) {
        struct node *x = lhs0 (t);
        k = to_new (T_STORE, 0); k->what = ctext (x); k->path = contents (x->kids, 0, x->count); k->qi = param_index (&fpt, x);
        v_push (tov, k);
      } else if (t->kind == T_RETURN) v_push (tov, to_new (T_RETURN, 0));
      else if (t->kind == T_CHAIN) {
        struct to *kind = t->sub;
        if (kind->kind == T_STORE && kind->qi >= 0) {
          /* stored by the callee into its parameter's field: map to our argument */
          struct its it;
          struct node *call = t->call, *arg;
          itemsof (call, 0, &it);
          arg = call->kids[kind->qi < it.n ? it.a[kind->qi] : 0];
          k = to_new (T_STORE, 0); k->what = ctext (arg); k->path = kind->path; k->qi = param_index (&fpt, arg);
          v_push (tov, k);
        } else v_push (tov, kind);
      } else if (t->kind == T_UNKNOWN) { k = to_new (T_UNKNOWN, 0); k->what = t->what; v_push (tov, k); }
      else if (t->kind == T_REALLOC) { k = to_new (T_UNKNOWN, 0); k->what = s_of ("realloc"); v_push (tov, k); }
    }
    for (i = 0; i < g->hand->n; i++) {
      struct node *fr = g->hand->v[i], *x = fr->count ? fr->kids[0] : 0;
      long ownd = 0;
      if (x && leaf (x)) own_walk (f, x, g, &ownd);
      if (!ownd) nhand++;
    }
    if (nhand) v_push (tov, to_new (T_FREE, 0));
    ps[pi] = alloc (sizeof (struct psum));
    ps[pi]->name = fpt.pn->v[pi]; ps[pi]->to = tov; ps[pi]->g = g;
  }
  sm0->p = ps;
  sm0->n = fpt.pn->n;
  return sm0;
}

/* ---- the allocations of a function: declarations and assignments */
struct asg { struct node *list, *node, *call; long at; struct str *word; };
struct alc { struct node *list, *decl, *call; long from, at, zero; struct str *name, *word; struct vec *type, *asg; };
static struct vec *allocations (struct node *f);
static long returns_owned (struct str *fname);
static int is_auto (struct node *n)
{
  long i = 0;
  while (alloc_w[i]) {
    long l = slen (alloc_w[i]);
    if (n->len == l + 15 && msame (n->text, (unsigned char *) alloc_w[i], l) && msame (n->text + l, (unsigned char *) " with auto free", 15)) return 1;
    i++;
  }
  return 0;
}
static struct str *allocword (struct node *n)
{
  if (leaf (n)) return 0;
  if (check ? in_set (ALLOCW, n) : is_auto (n)) return ctext (n);
  if (!check && h_find (fnmap, key (n)) && returns_owned (ctext (n))) return ctext (n);
  return 0;
}
/* whether a function returns a block of auto free (its caller owns it) */
static long returns_owned (struct str *fname)
{
  struct hent *he = h_find (retown, fname);
  struct node *f;
  struct vec *as;
  long r = 0, i, j;
  if (he) return he->iv;
  h_set (retown, fname, 0);
  f = h_pv (fnmap, fname);
  as = allocations (f);
  for (i = 0; i < as->n; i++) {
    struct alc *alo = as->v[i];
    struct olog *g = track (f, alo->list, alo->from, alo->name, s_of ("x"), 0);
    for (j = 0; j < g->to->n; j++) if (((struct to *) g->to->v[j])->kind == T_RETURN) r = 1;
  }
  h_set (retown, fname, r);
  return r;
}
/* the items p / = / (an allocation) after a declaration of p, in its scope */
static void asg_one (struct vec *r, struct node *n, long j0, struct str *p)
{
  long j;
  struct node **kk = n->kids;
  for (j = j0; j + 2 <= n->count - 1; j++) {
    struct node *v;
    struct str *w;
    if (!(is_s (kk[j], p) && leaf (kk[j]) && is (kk[j + 1], "=") && leaf (kk[j + 1]))) continue;
    v = kk[j + 2];
    if (j > 0 && (in_set (BINOP, kk[j - 1]) || is (kk[j - 1], "cast"))) continue;
    w = allocword (v);
    if (w) {
      struct asg *a = alloc (sizeof (struct asg));
      a->list = n; a->at = j; a->node = kk[j]; a->call = v; a->word = w;
      v_push (r, a);
    }
  }
}
static void asg_walk (struct vec *r, struct node *n, struct str *p)
{
  long i;
  asg_one (r, n, 0, p);
  for (i = 0; i < n->count; i++) asg_walk (r, n->kids[i], p);
}
static struct vec *assignments (struct node *l, long from, struct str *p)
{
  struct vec *r = v_new ();
  long i;
  asg_one (r, l, from, p);
  for (i = from; i < l->count; i++) asg_walk (r, l->kids[i], p);
  return r;
}
static void lists_walk (struct node *n, struct node *f, struct vec *ls, struct vec *sts)
{
  long i, s;
  if (n != f) {
    s = body_start (n, f);
    if (s >= 0) { v_push (ls, n); v_push (sts, (void *) s); }
  }
  for (i = 0; i < n->count; i++) lists_walk (n->kids[i], f, ls, sts);
}
static struct vec *allocations (struct node *f)
{
  struct vec *a = v_new (), *ls = v_new (), *sts = v_new ();
  struct fpart fpt;
  long x, i;
  fparts (f, &fpt);
  v_push (ls, f); v_push (sts, (void *) fpt.start);
  lists_walk (f, f, ls, sts);
  for (x = 0; x < ls->n; x++) {
    struct node *l = ls->v[x];
    long s = (long) sts->v[x], cnt = l->count;
    for (i = s; i < cnt; i++) {
      struct node *d = l->kids[i], **v;
      struct str *p, *w;
      struct vec *as;
      struct alc *alo;
      long ts, te, nv, text;
      if (!isdecl (d)) continue;
      p = declname (d);
      typerun (d, &ts, &te);
      if (!(te > ts && ispointer (d, ts, te))) continue;
      v = d->kids + te; nv = d->count - te;
      if (nv > 1 && is (v[0], "cast")) { v = v + 1; nv--; }
      w = nv == 1 ? allocword (v[0]) : 0;
      as = assignments (l, i + 1, p);
      if (!w && !as->n) continue;
      /* (no items is zero; a leaf 0 under char, u8 or i8 * pointer is the text "0": : / 0 is zero there) */
      text = is (d->kids[ts], "char") || is (d->kids[ts], "u8") || is (d->kids[ts], "i8");
      alo = alloc (sizeof (struct alc));
      alo->list = l; alo->from = i + 1; alo->at = i; alo->decl = d; alo->name = p; alo->word = w; alo->call = w ? v[0] : 0;
      alo->type = contents (d->kids, ts, te); alo->asg = as;
      alo->zero = !nv || (nv == 1 && leaf (v[0]) && is (v[0], "0") && !text) || (nv == 1 && is (v[0], ":") && v[0]->count == 1 && is (v[0]->kids[0], "0"));
      v_push (a, alo);
    }
  }
  return a;
}

/* ---- where a node stands, the header left out: its index chain (0: it has none) */
static struct node *chain_of (struct node *l, struct node *x)
{
  struct node *top = 0;
  if (x == l) return 0;
  while (x && x != l) {
    struct node *pp = par (x), *c;
    long i;
    if (!pp) return 0;
    i = index_in (pp, x);
    if (is (pp->kids[0], "header:") && i > 0) i--;
    c = mks (s_num (i));
    if (top) kid_add (c, top);
    top = c;
    x = pp;
  }
  if (!x) return 0;
  return top;
}
static void push_chain (struct node *in, struct node *l, struct node *x) { struct node *c = chain_of (l, x); if (c) kid_add (in, c); }

/* the last uses on each path in l from s (before item upto; -1: all) */
static struct node *last_use (struct node *n, struct pm *u, struct node *last)
{
  long i;
  if (pm_has (u, n)) last = n;
  for (i = 0; i < n->count; i++) last = last_use (n->kids[i], u, last);
  return last;
}
static void lastin (struct node *l, long s, struct pm *u, long upto, struct vec *r)
{
  struct its it;
  struct node **k = l->kids;
  long j, i, q;
  itemsof (l, s, &it);
  for (j = it.n - 1; j >= 0; j--) {
    long a = it.a[j], b = it.b[j];
    struct node *h = 0;
    if (upto >= 0 && !(b < upto)) continue;
    for (i = a; i <= b; i++) h = last_use (k[i], u, h);
    if (!h) continue;
    if (is (k[a], "if")) {
      long open = !is (k[b], "else"), conduse = 0;
      for (q = a; q <= b; q++) {
        struct node *bb = k[q], *c = 0;
        struct vec *in;
        long bs;
        if (!(is (bb, "if") || is (bb, "else if") || is (bb, "else"))) continue;
        bs = body0 (bb);
        for (i = 0; i < bs; i++) c = last_use (bb->kids[i], u, c);
        if (c) conduse = 1;
        in = v_new ();
        lastin (bb, bs, u, -1, in);
        if (in->n) { for (i = 0; i < in->n; i++) v_push (r, in->v[i]); }
        else if (c) v_push (r, c);
        else open = 1;
      }
      if (open && !conduse) lastin (l, s, u, a, r);
      return;
    }
    if (in_set (LOOPW, k[a])) {
      struct node *c = 0;
      long bs = body0 (k[a]);
      for (i = 0; i < bs; i++) c = last_use (k[a]->kids[i], u, c);
      v_push (r, c ? c : k[a]);
      return;
    }
    v_push (r, h);
    return;
  }
}

/* ---- injection */
struct val { long from; struct str *word; struct node *call, *free, *vnode; struct asg *asg; };
struct ent { struct str *name, *fname; struct olog *g; struct node *list, *owner; long from, moved, param; struct vec *values, *frees; };
struct own { struct str *p; struct node *path; struct ent *e; };
struct okey { struct str *fname, *on; struct vec *owns; };

static struct node *freenode (struct node *what) { struct node *n = mkc ("free"); kid_add (n, what); return n; }
static void insert_at (struct node *x, struct node *nw, long after)
{
  struct node *p = par (x);
  long i = index_in (p, x);
  kid_ins (p, i + after, nw);
  pm_set (parent, nw, p);
  parents (nw);
}
/* a return whose value uses the block: returned value: / T / expr, then the free, then return / returned value */
static struct node *through_temp (struct node *f, struct node *ret, struct node *fr)
{
  struct fpart fpt;
  struct node *tmp = mkc ("returned value:"), *r = mkc ("return"), *p = par (ret);
  long i;
  fparts (f, &fpt);
  for (i = fpt.ts; i < fpt.te; i++) kid_add (tmp, copy2 (f->kids[i]));
  for (i = 0; i < ret->count; i++) kid_add (tmp, ret->kids[i]);
  kid_add (r, mkc ("returned value"));
  i = index_in (p, ret);
  p->kids[i] = tmp;
  kid_ins (p, i + 1, fr);
  kid_ins (p, i + 2, r);
  pm_set (parent, tmp, p); pm_set (parent, fr, p); pm_set (parent, r, p);
  parents (tmp); parents (fr); parents (r);
  return r;
}

/* exits before the last use: return, a break or continue out of the list, a goto out of the region */
static void has_label (struct node *n, struct node *lab, long *in)
{
  long i;
  if (n->len == lab->len + 1 && msame (n->text, lab->text, lab->len) && n->text[lab->len] == ':' && !isdecl_typed (n)) *in = 1;
  for (i = 0; i < n->count; i++) has_label (n->kids[i], lab, in);
}
static void ex_walk (struct node *l, long s, long e, struct node *n, struct vec *x)
{
  long i;
  if (is (n, "return")) v_push (x, n);
  else if (is (n, "break") || is (n, "continue")) {
    struct node *u = par (n);
    long out = 1;
    while (u && u != l) {
      if (in_set (LOOPW, u) || (is (n, "break") && is (u, "switch"))) { out = 0; break; }
      u = par (u);
    }
    if (out) v_push (x, n);
  } else if (is (n, "goto") && n->count == 1 && leaf (n->kids[0])) {
    long in = 0;
    for (i = s; i <= e; i++) has_label (l->kids[i], n->kids[0], &in);
    if (!in) v_push (x, n);
  }
  for (i = 0; i < n->count; i++) ex_walk (l, s, e, n->kids[i], x);
}
static struct vec *exits (struct node *l, long s, long e)
{
  struct vec *x = v_new ();
  long i;
  for (i = s; i <= e; i++) ex_walk (l, s, e, l->kids[i], x);
  return x;
}

/* the frees of one value of a block: the exits' and the last one */
static struct vec *place (struct node *f, struct node *l, long from, struct olog *g, struct str *what)
{
  struct vec *made = v_new (), *xs;
  struct node **k = l->kids, *endnode, *endfirst, *fr;
  struct its it;
  long j, i, q, lastit = -1, e;
  itemsof (l, from, &it);
  for (j = it.n - 1; j >= 0 && lastit < 0; j--) {
    long hit = 0;
    for (i = it.a[j]; i <= it.b[j] && !hit; i++) for (q = 0; q < g->uses->n; q++) if (within (g->uses->v[q], k[i])) { hit = 1; break; }
    if (hit) lastit = j;
  }
  endnode = lastit >= 0 ? k[it.b[lastit]] : k[from - 1];
  endfirst = lastit >= 0 ? k[it.a[lastit]] : 0;
  /* exits up to the last item */
  e = lastit >= 0 ? it.b[lastit] : from - 1;
  xs = exits (l, from, e);
  for (i = 0; i < xs->n; i++) {
    struct node *x = xs->v[i];
    fr = freenode (mks (what));
    if (is (x, "return") && any_name (g, x)) through_temp (f, x, fr);
    else insert_at (x, fr, 0);
    v_push (made, fr);
  }
  /* (a last item that is a return is an exit itself, handled above) */
  if (endfirst && is (endfirst, "return") && it.a[lastit] == it.b[lastit]) return made;
  fr = freenode (mks (what));
  insert_at (endnode, fr, 1);
  v_push (made, fr);
  return made;
}

/* ---- check mode: a walk over each list's items, the block's state */
#define S_LIVE 1
#define S_FREED 2
#define S_GONE 3
#define S_END 4
#define S_NULL 5
struct ost { long s, m, mf, ml; };
struct cb { struct str *fname, *p; struct olog *g; struct pm *isuse, *ishand, *gone, *chainfree, *reall, *asgcall, *setother; };
static void warnf (struct str *m) { v_push (warns, m); }
static void cwarn (struct cb *C, char *what)
{
  struct str *w = s_of (what), *m = s_of (in_path);
  h_set (ccount, w, h_iv (ccount, w) + 1);
  s_cat (m, ": "); s_app (m, C->fname); s_cat (m, ": "); s_app (m, C->p); s_cat (m, ": "); s_cat (m, what);
  warnf (m);
}
static void st_set (struct ost *st, long s) { st->s = s; st->m = 0; st->mf = 0; st->ml = 0; }
static struct ost *st_copy (struct ost *a) { struct ost *r = alloc (sizeof (struct ost)); r->s = a->s; r->m = a->m; r->mf = a->mf; r->ml = a->ml; return r; }
/* the facts of a node, in the order they happen (its children first, then itself) */
static void sw (struct cb *C, struct node *n, struct ost *st)
{
  long i;
  if (st->s == S_GONE || st->s == S_END) return;
  if (pm_has (C->ishand, n)) {
    /* (free's own argument is not a use) */
    if (st->s == S_FREED) cwarn (C, st->m ? "possible double free" : "double free");
    else if (st->m) { if (st->mf) cwarn (C, "possible double free"); }
    st_set (st, S_FREED);
    return;
  }
  if (pm_has (C->reall, n)) {
    struct node *pp = par (n);
    i = index_in (pp, n);
    if (i >= 2 && is (pp->kids[i - 1], "=") && nhas (C->g, pp->kids[i - 2]))
      if (is_s (pp->kids[i - 2], C->p) && C->g->names->n == 1) cwarn (C, "possible leak: realloc's 0 loses the block");
  }
  for (i = 0; i < n->count; i++) sw (C, n->kids[i], st);
  if (pm_has (C->asgcall, n)) {
    /* p / = / malloc ...: p holds a new block from here (the one it held, not freed or given away, is lost) */
    if (st->s == S_LIVE && !pm_has (C->reall, n)) cwarn (C, st->m ? "possible leak (given another block)" : "leak (given another block)");
    else if (st->ml && !pm_has (C->reall, n)) cwarn (C, "possible leak (given another block)");
    st_set (st, S_LIVE);
    return;
  }
  if (pm_has (C->setother, n)) {
    /* (still holding it, it is lost to this walk: no warning) */
    st_set (st, st->s == S_LIVE || st->ml ? S_GONE : S_NULL);
    return;
  }
  if (pm_has (C->isuse, n)) {
    if (st->s == S_FREED || st->mf) cwarn (C, st->s == S_FREED && !st->m ? "use after free" : "possible use after free");
    if (pm_has (C->gone, n)) st_set (st, S_GONE);
    if (pm_has (C->chainfree, n)) st_set (st, S_FREED);
  }
}
static struct ost *sjoin (struct vec *v)
{
  struct ost *r = alloc (sizeof (struct ost)), *first = 0;
  long i, kl = 0, kf = 0, kn = 0, kg = 0, anym = 0, anyf = 0, anyl = 0;
  for (i = 0; i < v->n; i++) {
    struct ost *x = v->v[i];
    if (x->s == S_END) continue;
    if (!first) first = x;
    if (x->s == S_LIVE) kl = 1;
    if (x->s == S_FREED) kf = 1;
    if (x->s == S_NULL) kn = 1;
    if (x->s == S_GONE) kg = 1;
    if (x->m) anym = 1;
    if (x->s == S_FREED || x->mf) anyf = 1;
    if (x->s == S_LIVE || x->ml) anyl = 1;
  }
  if (!first) { st_set (r, S_END); return r; }
  r->m = kl + kf + kn + kg > 1 || anym;
  r->mf = r->m && anyf;
  r->ml = r->m && anyl;
  r->s = kl ? S_LIVE : kf ? S_FREED : kn ? S_NULL : S_GONE;
  return r;
}
static struct ost *join2 (struct ost *a, struct ost *b) { struct vec *v = v_new (); v_push (v, a); v_push (v, b); return sjoin (v); }
static void exitcheck (struct cb *C, struct ost *st, char *what)
{
  struct str *m;
  if (st->s == S_LIVE) m = s_of (st->m ? "possible leak (" : "leak (");
  else if (st->ml) m = s_of ("possible leak (");
  else return;
  s_cat (m, what); s_cat (m, ")");
  cwarn (C, (char *) m->p);
}
static int has_return (struct node *n)
{
  long i;
  if (is (n, "return")) return 1;
  for (i = 0; i < n->count; i++) if (has_return (n->kids[i])) return 1;
  return 0;
}
/* C's 0: a leaf 0, or : / cast (void, * pointer) / 0, or : / 0 */
static int isnull (struct node *x)
{
  struct str *w;
  long i, j;
  if (!is (x, ":")) return leaf (x) && is (x, "0");
  w = s_of ("");
  for (i = 0; i < x->count; i++) {
    struct node *y = x->kids[i];
    if (w->n) s_cat (w, " ");
    s_add (w, y->text, y->len);
    for (j = 0; j < y->count; j++) { s_cat (w, " "); s_add (w, y->kids[j]->text, y->kids[j]->len); }
  }
  return s_is (w, "0") || s_is (w, "cast void * pointer 0");
}
static struct ost *lw (struct cb *C, struct node *l, long s, struct ost *st, long inloop, long insw)
{
  struct its it;
  struct node **k = l->kids;
  long j, i, q;
  itemsof (l, s, &it);
  for (j = 0; j < it.n; j++) {
    long a = it.a[j], b = it.b[j];
    struct node *n0 = k[a];
    if (st->s == S_GONE || st->s == S_END) break;
    /* a block (: alone), a label and the statements under it: in their order */
    if (a == b && !leaf (n0) && (is (n0, ":") || (colon_end (n0) && !isdecl_typed (n0)))) { st = lw (C, n0, 0, st, inloop, insw); continue; }
    /* switch: each case from the state before it (and the state as it is when no default), joined after it; a break leaves the switch */
    if (is (n0, "switch")) {
      struct vec *outs = v_new ();
      long bs = body0 (n0), hasdef = 0;
      for (i = 0; i < bs; i++) sw (C, n0->kids[i], st);
      for (i = bs; i < n0->count; i++) {
        struct node *c = n0->kids[i];
        struct ost *in;
        long cst;
        if (!(is (c, "case") || is (c, "default"))) continue;
        if (is (c, "default")) hasdef = 1;
        cst = body0 (c);
        in = st_copy (st);
        for (q = 0; q < cst; q++) sw (C, c->kids[q], in);
        v_push (outs, lw (C, c, cst, in, 0, 1));
      }
      if (!hasdef) v_push (outs, st);
      st = sjoin (outs);
      continue;
    }
    if (is (n0, "if")) {
      struct vec *outs = v_new ();
      long hasel = 0, prevset = 0, x;
      for (x = a; x <= b; x++) {
        struct node *bb = k[x], **cv;
        struct ost *bst, *in;
        long bs, ncv, nullbr, setbr, r;
        if (!(is (bb, "if") || is (bb, "else if") || is (bb, "else"))) continue;
        bs = body0 (bb);
        bst = st_copy (st);
        for (i = 0; i < bs; i++) sw (C, bb->kids[i], bst);
        /* if / p / == / 0 (or C's (void *) 0, or ! / p): p is 0 in the branch; if / p / != / 0 (or p alone): in its else */
        cv = alloc ((bs + 1) * sizeof (struct node *));
        ncv = 0;
        for (i = 0; i < bs; i++) if (!is (bb->kids[i], "line")) { cv[ncv] = bb->kids[i]; ncv++; }
        /* (C's __builtin_expect ((long) (p == 0), 0) is cast / long / : / p == 0; (p == 0) is : / p == 0) */
        for (r = 0; r < 4; r++) {
          if (ncv == 2 && is (cv[0], "cast") && is (cv[1], ":")) { ncv = cv[1]->count; cv = cv[1]->kids; }
          else if (ncv == 1 && is (cv[0], ":")) { ncv = cv[0]->count; cv = cv[0]->kids; }
        }
        nullbr = (ncv == 3 && leaf (cv[0]) && nhas (C->g, cv[0]) && is (cv[1], "==") && isnull (cv[2]))
          || (ncv == 3 && leaf (cv[2]) && nhas (C->g, cv[2]) && is (cv[1], "==") && isnull (cv[0]))
          || (ncv == 2 && is (cv[0], "!") && leaf (cv[1]) && nhas (C->g, cv[1]));
        setbr = (ncv == 3 && leaf (cv[0]) && nhas (C->g, cv[0]) && is (cv[1], "!=") && isnull (cv[2]))
          || (ncv == 1 && leaf (cv[0]) && nhas (C->g, cv[0]));
        if (is (bb, "else") && prevset) nullbr = 1;
        prevset = is (bb, "if") && setbr;
        if (is (bb, "else")) hasel = 1;
        in = st_copy (bst);
        /* (null there, whatever the paths before gave it) */
        if (nullbr && (in->s == S_LIVE || in->m)) st_set (in, S_NULL);
        v_push (outs, lw (C, bb, bs, in, inloop, insw));
        st = bst;
      }
      if (!hasel) v_push (outs, st);
      st = sjoin (outs);
      if (st->s == S_NULL) for (i = 0; i < outs->n; i++) if (((struct ost *) outs->v[i])->s == S_LIVE) st->s = S_LIVE;
      continue;
    }
    if (in_set (LOOPW, n0)) {
      long bs = body0 (n0);
      struct ost *in = st_copy (st);
      if (is (n0, "do while")) in = lw (C, n0, 0, in, 1, 0);
      else { for (i = 0; i < bs; i++) sw (C, n0->kids[i], in); in = lw (C, n0, bs, in, 1, 0); }
      st = join2 (st, in);
      continue;
    }
    if (is (n0, "break") && insw) break;
    if (is (n0, "break") || is (n0, "continue") || is (n0, "goto")) {
      /* out of the block's list: its exit; out of a loop inside it, or a goto: that path is left */
      if (!inloop && !is (n0, "goto")) exitcheck (C, st, is (n0, "break") ? "at a break" : "at a continue");
      st->s = S_END;
      break;
    }
    for (q = a; q <= b; q++) {
      long ret = has_return (k[q]);
      sw (C, k[q], st);
      if (ret && is (n0, "return")) { if (st->s != S_GONE) exitcheck (C, st, "at a return"); st->s = S_END; }
    }
  }
  return st;
}
static void check_block (struct str *fname, struct node *f, struct alc *a)
{
  struct cb C;
  struct olog *g = track (f, a->list, a->from, a->name, a->word, a->type);
  struct ost *st, *end;
  long i, j;
  C.fname = fname; C.p = a->name; C.g = g;
  C.isuse = pm_new (); C.ishand = pm_new (); C.gone = pm_new (); C.chainfree = pm_new (); C.reall = pm_new (); C.asgcall = pm_new (); C.setother = pm_new ();
  for (i = 0; i < g->uses->n; i++) pm_put (C.isuse, g->uses->v[i]);
  for (i = 0; i < g->hand->n; i++) pm_put (C.ishand, g->hand->v[i]);
  for (i = 0; i < g->to->n; i++) {
    struct to *t = g->to->v[i];
    if (t->kind != T_CHAIN || t->sub->kind != T_FREE) pm_put (C.gone, t->n);
    else pm_put (C.chainfree, t->n);
    if (t->kind == T_REALLOC) pm_put (C.reall, t->call);
  }
  for (i = 0; i < a->asg->n; i++) pm_put (C.asgcall, ((struct asg *) a->asg->v[i])->call);
  /* p / = / a value not from an allocation and not of the block (p = NULL after free): p no longer holds it */
  for (i = 0; i < g->moved->n; i++) {
    struct mv *m2 = g->moved->v[i];
    long of = 0;
    if (!s_is (m2->op, "=")) continue;
    if (m2->nrhs == 1 && pm_has (C.asgcall, m2->rhs[0])) continue;
    for (j = 0; j < m2->nrhs; j++) if (any_name (g, m2->rhs[j])) of = 1;
    if (!of) pm_put (C.setother, m2->n);
  }
  st = alloc (sizeof (struct ost));
  st_set (st, a->word ? S_LIVE : S_NULL);
  end = lw (&C, a->list, a->from, st, 0, 0);
  if (end->s != S_GONE && end->s != S_END) exitcheck (&C, end, "at the end of its block");
}

/* ---- the headers */
static int same_strs (struct vec *a, struct vec *b)
{
  long i;
  if (a->n != b->n) return 0;
  for (i = 0; i < a->n; i++) if (!s_eq (a->v[i], b->v[i])) return 0;
  return 1;
}
static struct node *typesnode (struct vec *t)
{
  struct node *n = mkc ("types:");
  long i, j, q;
  for (i = 0; i < t->n; i++) {
    struct vec *x = t->v[i];
    struct node *c;
    long seen = 0;
    for (j = 0; j < i; j++) if (same_strs (t->v[j], x)) seen = 1;
    if (seen) continue;
    c = mkc (":");
    for (q = 0; q < x->n; q++) kid_add (c, mks (x->v[q]));
    kid_add (n, c);
  }
  return n;
}
static struct node *pathcopy (struct node *x) { return copy2 (x); }
static struct node *entry (struct node *l, struct ent *e)
{
  struct olog *g = e->g;
  struct node *en = mks (s_join (e->name, ":", s_of ("")));
  struct node *from, *ul = mkc ("uses:"), *la = mkc ("last:"), *nm = mkc ("names:"), *tov = mkc ("to:"), *fr = mkc ("free:"), *o;
  struct pm *u = pm_new ();
  struct vec *lv = v_new (), *names;
  long i, j, multi = 0;
  o = mks (g->origin);
  if (e->values->n && ((struct val *) e->values->v[0])->call && g->origin->n >= 7 && msame (g->origin->p, (unsigned char *) "realloc", 7)) {
    struct node *call = ((struct val *) e->values->v[0])->call;
    for (i = 0; i < call->count; i++) if (leaf (call->kids[i])) { kid_add (o, mkn (call->kids[i]->text, call->kids[i]->len)); break; }
  }
  from = mkc ("from:"); kid_add (from, o);
  for (i = 0; i < g->uses->n; i++) { push_chain (ul, l, g->uses->v[i]); pm_put (u, g->uses->v[i]); }
  lastin (l, e->from, u, -1, lv);
  for (i = 0; i < lv->n; i++) push_chain (la, l, lv->v[i]);
  names = v_new ();
  for (i = 0; i < g->names->n; i++) if (!s_eq (g->names->v[i], e->name)) v_push (names, g->names->v[i]);
  v_sort_str (names);
  for (i = 0; i < names->n; i++) kid_add (nm, mks (names->v[i]));
  for (i = 0; i < g->to->n; i++) {
    struct to *t = g->to->v[i];
    if (t->kind == T_RETURN) kid_add (tov, mkc ("return"));
    else if (t->kind == T_STORE) kid_add (tov, pathcopy (lhs0 (t)));
    else if (t->kind == T_CHAIN || t->kind == T_THROUGH) { struct node *c = mks (t->what); kid_add (c, mks (t->pname)); kid_add (tov, c); }
    else if (t->kind == T_REALLOC) {
      struct node *call = t->call, *d = par (call);
      if (d && colon_end (d)) kid_add (tov, mks (declname (d)));
      else if (d && index_in (d, call) >= 2) { struct node *x = d->kids[index_in (d, call) - 2]; kid_add (tov, mkn (x->text, x->len)); }
      else kid_add (tov, mkn (call->text, call->len));
    } else if (t->kind == T_UNKNOWN) { struct node *c = mkc ("unknown"); kid_add (c, mks (t->what)); kid_add (tov, c); }
  }
  for (i = 0; i < e->frees->n; i++) push_chain (fr, l, e->frees->v[i]);
  /* given a block again: one log per value; the free before a value ends the one before it, the last
     value's are the exits' and the last (and, from 0, the free before the first, which a loop reaches) */
  for (i = 0; i < e->values->n; i++) if (((struct val *) e->values->v[i])->asg) multi = 1;
  if (multi) {
    struct vec *v = e->values;
    for (i = 0; i < v->n; i++) {
      struct val *x = v->v[i];
      struct node *vn = mkc ("value:"), *c = mkc ("from:"), *fr2 = mkc ("free:");
      kid_add (c, mks (x->word));
      kid_add (vn, c);
      if (x->asg) { struct node *at = mkc ("at:"); push_chain (at, l, x->asg->node); kid_add (vn, at); }
      if (i < v->n - 1) { struct val *y = v->v[i + 1]; if (y->free) push_chain (fr2, l, y->free); }
      else {
        struct val *y = v->v[0];
        for (j = 0; j < e->frees->n; j++) push_chain (fr2, l, e->frees->v[j]);
        if (y->asg && y->free) push_chain (fr2, l, y->free);
      }
      if (fr2->count) kid_add (vn, fr2);
      x->vnode = vn;
    }
  }
  if (!multi) kid_add (en, from);
  if (ul->count) kid_add (en, ul);
  if (la->count) kid_add (en, la);
  if (nm->count) kid_add (en, nm);
  if (g->types->n) kid_add (en, typesnode (g->types));
  if (tov->count) kid_add (en, tov);
  if (e->owner) { struct node *ow = mkc ("owner:"); kid_add (ow, pathcopy (e->owner)); kid_add (en, ow); }
  if (multi) { for (i = 0; i < e->values->n; i++) kid_add (en, ((struct val *) e->values->v[i])->vnode); }
  else if (fr->count) kid_add (en, fr);
  return en;
}

/* ---- the run */
static void add_entry (struct node *l, struct ent *e, long first)
{
  struct vec *v = pm_get (entries, l);
  if (!v) { v = v_new (); pm_set (entries, l, v); v_push (lists, l); }
  if (first) { v_push (v, 0); { long i; for (i = v->n - 1; i > 0; i--) v->v[i] = v->v[i - 1]; } v->v[0] = e; }
  else v_push (v, e);
}
struct one { struct str *fname; struct node *f; struct alc *a; };
static struct str *cat3s (struct str *a, char *b, struct str *c) { struct str *x = s_dup (a); s_cat (x, b); s_app (x, c); return x; }
static void warn3 (struct str *fname, struct str *p, struct str *rest) { struct str *m = cat3s (fname, ": ", p); s_cat (m, ": "); s_app (m, rest); warnf (m); }
static int owner_known (struct vec *all, struct str *fname, struct node *x)
{
  long i;
  for (i = 0; i < all->n; i++) { struct one *o = all->v[i]; if (is_s (x, o->a->name) && s_eq (o->fname, fname)) return 1; }
  return 0;
}
static void own_add (struct str *fname, struct node *x, struct own *o)
{
  struct str *k = cat3s (fname, "/", ctext (x));
  struct okey *ok = h_pv (owned, k);
  if (!ok) { ok = alloc (sizeof (struct okey)); ok->fname = fname; ok->on = ctext (x); ok->owns = v_new (); h_setp (owned, k, ok); }
  v_push (ok->owns, o);
}
static struct ent *entry_of (struct str *fname, struct str *on)
{
  long i, j;
  for (i = 0; i < lists->n; i++) {
    struct vec *v = pm_get (entries, lists->v[i]);
    for (j = 0; j < v->n; j++) { struct ent *e = v->v[j]; if (e->fname && s_eq (e->name, on) && s_eq (e->fname, fname)) return e; }
  }
  return 0;
}
/* owners free what they own first; an owner that is itself owned gets its frees (before its owner's) first */
static struct pm *ownerof;
static struct hash *odone;
static struct vec *oorder;
static void order (struct str *k)
{
  struct okey *ok = h_pv (owned, k);
  struct ent *oe;
  if (h_find (odone, k)) return;
  h_set (odone, k, 1);
  oe = entry_of (ok->fname, ok->on);
  if (oe && pm_get (ownerof, oe)) order (pm_get (ownerof, oe));
  v_push (oorder, k);
}
static void hexout (struct str *s, unsigned char *h)
{
  static char *hx = "0123456789abcdef";
  long i;
  for (i = 0; i < 32; i++) { s_chr (s, hx[h[i] >> 4]); s_chr (s, hx[h[i] & 15]); }
}
static void usage (void) { e_str ("usage: ffown.pl [-c | -u] [-s shared.ff.txt] [-I tree]... tree [out]\n"); cp_exit (255); }

int ffown_main (int argc, char **argv)
{
  struct node *root;
  struct vec *incpaths = v_new (), *all;
  char *shared = "shared.ff.txt";
  long a = 1, i, j, q, x;
  /* --- options */
  while (a < argc && argv[a][0] == '-') {
    char *o = argv[a];
    a++;
    if (mc (o, "^-c$")) check = 1;
    else if (mc (o, "^-u$")) undoonly = 1;
    else if (mc (o, "^-s$") && a < argc) { shared = argv[a]; a++; }
    else if (mc (o, "^-I$") && a < argc) { v_push (incpaths, argv[a]); a++; }
    else usage ();
  }
  if (a >= argc || (check && undoonly)) usage ();
  in_path = argv[a];
  out_path = a + 1 < argc ? argv[a + 1] : in_path;
  BINOP = set_of (binop_w); ASSIGN = set_of (assign_w); POST = set_of (post_w); PRE = set_of (pre_w); TYPEW = set_of (typew_w);
  ATTRL = set_of (attrl_w); ATTRN = set_of (attrn_w); KEYW = set_of (keyw_w); LOOPW = set_of (loop_w); ALLOCW = set_of (alloc_w);
  W_PTR = (char *) w_ptr ()->p; W_ADDR = (char *) w_addr ()->p;
  h_set (POST, w_ptr (), 1); h_set (POST, w_addr (), 1); h_set (TYPEW, w_ptr (), 1); h_set (KEYW, w_ptr (), 1); h_set (KEYW, w_addr (), 1);
  BORROW = h_new (); fnmap = h_new (); typenames = h_new (); fnptrtype = h_new (); fields = h_new (); asmfn = h_new ();
  summ = h_new (); reached = h_new (); retown = h_new (); ccount = h_new (); owned = h_new ();
  fnof = pm_new (); parent = pm_new (); oldfree = pm_new (); locals = pm_new (); entries = pm_new ();
  incs = v_new (); progfns = v_new (); warns = v_new (); lists = v_new ();

  /* --- the trees */
  root = load (in_path);
  for (i = 0; i < incpaths->n; i++) v_push (incs, load (incpaths->v[i]));
  /* include path, first on a program page: that tree too (from the folder of the tree) */
  {
    struct str *dir;
    long l = slen (in_path), s = -1;
    for (i = 0; i < l; i++) if (in_path[i] == '/') s = i;
    dir = s >= 0 ? s_new ((unsigned char *) in_path, s) : s_of (".");
    for (i = 0; i < root->count; i++) {
      struct node *n = root->kids[i];
      struct str *f;
      if (!(is (n, "include") && n->count == 1)) continue;
      f = ctext (n->kids[0]);
      if (!(f->n && f->p[0] == '/')) f = cat3s (dir, "/", f);
      if (f_exists ((char *) f->p)) v_push (incs, load ((char *) f->p));
    }
  }
  /* known borrowers: the shared page's list */
  if (f_exists (shared)) {
    struct vec *ks = kids_of (load (shared));
    for (i = 0; i < ks->n; i++) {
      struct node *k = ks->v[i];
      if (is (k, "known borrowers:")) for (j = 0; j < k->count; j++) h_set (BORROW, ctext (k->kids[j]), 1);
    }
  }
  types_of (root);
  for (i = 0; i < incs->n; i++) types_of (incs->v[i]);
  if (!check) { undo (root); unfree (root); }
  /* an include run through ffown itself: read as its author wrote it (its headers would hide its functions' return types) */
  for (i = 0; i < incs->n; i++) { undo (incs->v[i]); unfree (incs->v[i]); }
  if (undoonly) { ow_hash (root); output (root); return 0; }
  scan (root, 1);
  for (i = 0; i < incs->n; i++) scan (incs->v[i], 0);
  parents (root);
  for (i = 0; i < incs->n; i++) parents (incs->v[i]);

  if (check) {
    long na = 0, tot = 0;
    struct vec *ks;
    struct str *m;
    for (i = 0; i < progfns->n; i++) {
      struct node *f = h_pv (fnmap, progfns->v[i]);
      struct vec *as = allocations (f);
      for (j = 0; j < as->n; j++) { na++; check_block (progfns->v[i], f, as->v[j]); }
    }
    for (i = 0; i < warns->n; i++) { e_str ("ffown: "); e_s (warns->v[i]); e_str ("\n"); }
    ks = h_sorted (ccount);
    for (i = 0; i < ks->n; i++) tot += h_iv (ccount, ks->v[i]);
    m = s_of ("ffown: ");
    s_cat (m, in_path); s_cat (m, ": "); s_app (m, s_num (progfns->n)); s_cat (m, " functions, "); s_app (m, s_num (na));
    s_cat (m, " blocks of malloc, "); s_app (m, s_num (tot)); s_cat (m, " warnings");
    for (i = 0; i < ks->n; i++) { s_cat (m, "; "); s_app (m, ks->v[i]); s_cat (m, " "); s_app (m, s_num (h_iv (ccount, ks->v[i]))); }
    s_cat (m, "\n");
    e_s (m);
    return 0;
  }

  all = v_new ();
  for (i = 0; i < progfns->n; i++) {
    struct node *f = h_pv (fnmap, progfns->v[i]);
    struct vec *as = allocations (f);
    for (j = 0; j < as->n; j++) { struct one *o = alloc (sizeof (struct one)); o->fname = progfns->v[i]; o->f = f; o->a = as->v[j]; v_push (all, o); }
  }
  for (x = 0; x < all->n; x++) {
    struct one *o = all->v[x];
    struct str *fname = o->fname, *p = o->a->name;
    struct node *f = o->f, *l = o->a->list;
    struct alc *alo = o->a;
    struct vec *values = v_new (), *nto;
    struct pm *selfre = pm_new ();
    struct olog *g;
    struct ent *e;
    long nesc = 0, nre = 0;
    if (alo->word) { struct val *v = alloc (sizeof (struct val)); v->from = alo->from; v->word = alo->word; v->call = alo->call; v_push (values, v); }
    for (i = 0; i < alo->asg->n; i++) { struct asg *s = alo->asg->v[i]; struct val *v = alloc (sizeof (struct val)); v->asg = s; v->word = s->word; v->call = s->call; v_push (values, v); }
    if (alo->asg->n && !alo->word && !alo->zero) { warn3 (fname, p, s_of ("given a block of auto free, but it starts as another value: not freed")); continue; }
    g = track (f, l, alo->from, p, alo->word ? alo->word : ((struct val *) values->v[0])->word, alo->type);
    for (i = 0; i < values->n; i++) { struct val *v = values->v[i]; if (v->asg && starts (v->asg->call, "realloc")) pm_put (selfre, v->asg->call); }
    nto = v_new ();
    for (i = 0; i < g->to->n; i++) { struct to *t = g->to->v[i]; if (!(t->kind == T_REALLOC && pm_has (selfre, t->call))) v_push (nto, t); }
    g->to = nto;
    for (i = 0; i < g->to->n; i++) { struct to *t = g->to->v[i]; if (t->kind != T_REALLOC && t->kind != T_THROUGH) nesc++; if (t->kind == T_REALLOC) nre++; }
    e = alloc (sizeof (struct ent));
    e->name = p; e->g = g; e->list = l; e->from = alo->from; e->values = values; e->frees = v_new (); e->fname = fname;
    add_entry (l, e, 0);
    for (i = 0; i < g->hand->n; i++) warn3 (fname, p, s_of ("a free not made by ffown (hand-written): ffown makes none"));
    for (i = 0; i < g->moved->n; i++) {
      struct mv *m2 = g->moved->v[i];
      struct str *w;
      if (s_is (m2->op, "=") && m2->nrhs == 1 && allocword (m2->rhs[0])) continue;
      w = s_of ("the pointer itself changes ("); s_app (w, p); s_cat (w, " "); s_app (w, m2->op); s_cat (w, "): its free needs the block's start: not freed");
      warn3 (fname, p, w);
      e->moved = 1;
    }
    for (i = 0; i < g->to->n; i++) {
      struct to *t = g->to->v[i];
      if (t->kind == T_UNKNOWN) { struct str *w = s_of ("goes to "); s_app (w, t->what); s_cat (w, ", which ffown cannot see: not freed"); warn3 (fname, p, w); }
      else if (t->kind == T_STORE) {
        struct node *xl0 = lhs0 (t);
        if (owner_known (all, fname, xl0)) {
          struct own *ow = alloc (sizeof (struct own));
          ow->p = p; ow->path = xl0; ow->e = e;
          own_add (fname, xl0, ow);
          e->owner = xl0;
        } else {
          struct str *w = s_of ("kept in ");
          for (j = 0; j < t->nlhs; j++) { if (j) s_cat (w, " "); s_add (w, t->lhs[j]->text, t->lhs[j]->len); }
          s_cat (w, ", which ffown does not own: not freed");
          warn3 (fname, p, w);
        }
      } else if (t->kind == T_CHAIN) {
        struct to *kind = t->sub;
        if (kind->kind == T_STORE && kind->qi >= 0) {
          struct its it;
          struct node *call = t->call, *arg, *path;
          itemsof (call, 0, &it);
          arg = call->kids[kind->qi < it.n ? it.a[kind->qi] : 0];
          path = mkn (arg->text, arg->len);
          for (j = 0; j < kind->path->n; j++) kid_add (path, mks (kind->path->v[j]));
          if (owner_known (all, fname, arg)) {
            struct own *ow = alloc (sizeof (struct own));
            ow->p = p; ow->path = path; ow->e = e;
            own_add (fname, arg, ow);
            e->owner = path;
          } else { struct str *w = s_dup (t->what); s_cat (w, " keeps it in its "); s_app (w, kind->what); s_cat (w, ": not freed"); warn3 (fname, p, w); }
        } else if (kind->kind == T_FREE) { struct str *w = s_dup (t->what); s_cat (w, " frees it by hand: not freed again"); warn3 (fname, p, w); }
        else {
          struct str *w = s_dup (t->what);
          s_cat (w, " keeps it");
          if (kind->what && kind->what->n && !s_is (kind->what, "0")) { s_cat (w, " ("); s_app (w, kind->what); s_cat (w, ")"); }
          s_cat (w, ": not freed");
          warn3 (fname, p, w);
        }
      }
    }
    if (nesc || e->moved || g->hand->n || nre) continue;
    /* one value: its frees; values again: a free before each new value, then the last */
    for (i = 0; i < values->n; i++) {
      struct val *v = values->v[i];
      struct asg *s = v->asg;
      struct node *fr;
      long re = 0;
      if (!s) continue;
      if (starts (s->call, "realloc")) for (j = 0; j < s->call->count; j++) if (is_s (s->call->kids[j], p)) re = 1;
      if (re) continue;
      fr = freenode (mks (p));
      insert_at (s->node, fr, 0);
      v->free = fr;
    }
    e->frees = place (f, l, alo->from, g, p);
  }

  /* owners free what they own first; an owner that is itself owned gets its frees (before its owner's) first */
  {
    struct vec *ks = h_sorted (owned);
    ownerof = pm_new (); odone = h_new (); oorder = v_new ();
    for (i = 0; i < ks->n; i++) {
      struct okey *ok = h_pv (owned, ks->v[i]);
      for (j = 0; j < ok->owns->n; j++) pm_set (ownerof, ((struct own *) ok->owns->v[j])->e, ks->v[i]);
    }
    for (i = 0; i < ks->n; i++) order (ks->v[i]);
    for (i = 0; i < oorder->n; i++) {
      struct okey *ok = h_pv (owned, oorder->v[i]);
      struct ent *oe = entry_of (ok->fname, ok->on);
      if (!oe) continue;
      for (j = 0; j < oe->frees->n; j++) {
        struct node *fr = oe->frees->v[j];
        for (q = 0; q < ok->owns->n; q++) {
          struct own *ow = ok->owns->v[q];
          struct node *fr2 = freenode (copy2 (ow->path));
          insert_at (fr, fr2, 0);
          v_push (ow->e->frees, fr2);
        }
      }
    }
  }

  /* the callees a chain reaches: their pointer parameters */
  for (x = 0; x < progfns->n; x++) {
    struct str *fname = progfns->v[x];
    struct node *f;
    struct fpart fpt;
    struct fsum *s;
    struct vec *pe = v_new ();
    if (!h_find (reached, fname)) continue;
    f = h_pv (fnmap, fname);
    fparts (f, &fpt);
    s = summary (fname);
    for (i = 0; i < s->n; i++) {
      struct psum *ps = s->p[i];
      struct ent *e;
      if (!ps) continue;
      e = alloc (sizeof (struct ent));
      e->name = ps->name;
      e->g = track (f, f, fpt.start, ps->name, s_of ("parameter"), ps->g->types->n ? ps->g->types->v[0] : 0);
      e->list = f; e->from = fpt.start; e->values = v_new (); e->frees = v_new (); e->param = 1;
      v_push (pe, e);
    }
    for (i = pe->n - 1; i >= 0; i--) add_entry (f, pe->v[i], 1);
  }

  /* the headers, then their of: (the list's hash, which leaves headers out); every list's log made before any header goes in */
  {
    struct vec *hs = v_new ();
    for (i = 0; i < lists->n; i++) {
      struct node *l = lists->v[i], *h = mkc ("header:"), *of = mkc ("of:"), *us = mkc ("uses:");
      struct vec *v = pm_get (entries, l);
      struct str *z = s_of ("");
      for (j = 0; j < 64; j++) s_cat (z, "0");
      kid_add (of, mks (z));
      for (j = 0; j < v->n; j++) kid_add (us, entry (l, v->v[j]));
      kid_add (h, of); kid_add (h, us);
      v_push (hs, h);
    }
    for (i = 0; i < lists->n; i++) kid_ins (lists->v[i], 0, hs->v[i]);
    ow_hash (root);
    for (i = 0; i < lists->n; i++) {
      struct node *l = lists->v[i], *leafof = ((struct node *) hs->v[i])->kids[0]->kids[0];
      struct str *hx = s_of ("");
      hexout (hx, l->hash);
      leafof->text = hx->p; leafof->len = hx->n;
    }
  }
  output (root);
  for (i = 0; i < warns->n; i++) { e_str ("ffown: "); e_str (in_path); e_str (": "); e_s (warns->v[i]); e_str ("\n"); }
  return 0;
}
