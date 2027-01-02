/* Copyright (C) 2026 Nico Verrijdt
   This file is part of ttp. It is free software: you can redistribute it
   and/or modify it under the terms of the GNU General Public License as
   published by the Free Software Foundation, version 3 of the License.
   It comes with no warranty. See the file LICENSE for the full text.  */


static struct cs_ex *cl_p (struct cs_ex *e)
{
  while (e->paren > 0) {
    struct cs_ex *w = cs_mk (E_PAREN, e->t, e->lv);
    e->paren = e->paren - 1;
    w->paren = e->paren;
    e->paren = 0;
    cs_add (w, e);
    e = w;
  }
  return e;
}

static struct cs_ex *cl_k (struct cs_ex *e, long i) { e->kid[i] = cl_p (e->kid[i]); return e->kid[i]; }
static struct cs_ex *cl_strip (struct cs_ex *n) { while (n->k == E_ICE || n->k == E_CONST) n = cl_k (n, 0); return n; }
static int cl_name_is (struct cs_ex *e, char *s) { return e->name && same (e->name, e->nlen, s); }
static char *cl_name_of (struct cs_ex *e) { return cl_copy (e->name, e->nlen); }
/* (C++: a constructor's name, its class's as written (F struct prog), a destructor's ~ and that) */
static char *cl_structor_name (struct cs_decl *d)
{
  struct cl_list *t = cl_ct (cs_rec_ty (d->cls));
  char *c = cl_copy (t->v[0]->text, t->v[0]->len);
  if (d->mkind == 3) return cl_cat ("~", c);
  return c;
}
/* ---- C++: overloads' names (Q5, the user's choices of 2026-12-11) ---- */
static char *cl_txt (struct node *n);
/* a parameter's type words in a variant's name (the user's, 2026-12-11): the tree's type run's, joined by spaces, but an
   integer type's C++ words (unsigned long, long long, signed char: the same on every target), bool C++'s word; const a
   word before its base type; a function's type its result's words, then its parameters' in parentheses, a comma between
   two, nested as they come (apply int (int, int) * pointer, int); a typedef as its type; the parameter's own const is
   none of them */
static char *cl_vwords (struct cs_ty *t);
static char *cl_vbase (struct cs_ty *c)
{
  static char *iw[] = { "bool", "char", "signed char", "unsigned char", "short", "unsigned short", "int", "unsigned int", "long", "unsigned long", "long long", "unsigned long long", "__int128", "unsigned __int128" };
  struct cl_list *old;
  if (c->k >= TY_BOOL && c->k <= TY_UINT128) return iw[c->k - TY_BOOL];
  if (c->k == TY_FUNC) {
    char *s;
    long i = 0;
    s = cl_cat (cl_vwords (c->to), " (");
    while (i < c->np) { s = cl_cat3 (s, i ? ", " : "", cl_vwords (c->ps[i])); i++; }
    if (c->var) s = cl_cat (s, c->np ? ", ..." : "...");
    return cl_cat (s, ")");
  }
  old = cl_ct (c);
  if (old->n != 1 || old->v[0]->count) cl_fail ("an overload's parameter of that type:", cl_txt (old->v[0]));
  return cl_txt (old->v[0]);
}
static char *cl_vwords (struct cs_ty *t)
{
  struct cs_ty *c = cs_canon (cs_unqual (t)), *b = c;
  char *s, *post = "";
  int cnst = 0;
  while (b->k == TY_PTR) {
    struct cs_ty *to = cs_canon (b->to);
    int q = cs_quals (b->to) & (Q_CONST | Q_VOLATILE);
    if (q & Q_VOLATILE) cl_fail ("an overload with a parameter of a volatile type", 0);
    if (q && to->k == TY_PTR) cl_fail ("an overload with a parameter of a const address under an address", 0);
    post = cl_cat3 (" ", b->ref == 1 ? C->w_lref : b->ref == 2 ? C->w_rref : C->w_ptr, post);
    cnst = q & Q_CONST;
    b = to;
  }
  if (b == c && (cs_quals (c) & (Q_CONST | Q_VOLATILE))) cl_fail ("an overload's parameter of a qualified type", 0);
  if (b->k == TY_ARRAY) cl_fail ("an overload's parameter of an address of an array", 0);
  s = cl_vbase (cs_canon (cs_unqual (b)));
  if (cnst) s = cl_cat ("const ", s);
  return cl_cat (s, post);
}
/* a method's own name: a conversion operator's is operator and its type's words (operator bool, operator const char *
   pointer: the user's 2a of Q7, 2026-12-13) */
static char *cl_mbase (struct cs_decl *d)
{
  if (d->conv) return cl_cat ("operator ", cl_vwords (cs_canon (d->t)->to));
  return cl_copy (d->name, d->nlen);
}
/* a variant's name: base, then each parameter's type words, a comma between two (the user's, 2026-12-11: f long, long
   is not f long long), ... for more arguments, const for a const method */
static char *cl_vfull (char *base, struct cs_decl *d)
{
  struct cs_ty *f = cs_canon (d->t);
  char *s = base;
  long i = 0;
  while (i < f->np) { s = cl_cat3 (s, i ? ", " : " ", cl_vwords (f->ps[i])); i++; }
  if (f->var) s = cl_cat (s, f->np ? ", ..." : " ...");
  if (d->mconst) s = cl_cat (s, " const");
  if (cstrlen (s) > 255) cl_fail ("a name of an overload over 255 bytes:", s);
  /* (two overloads whose types have the same words on this target: unsigned long and unsigned long long are u64) */
  {
    char *at = cl_cat3 (d->cls ? cl_copy (d->cls->tag, d->cls->tlen) : "", "\t", s), *k = cl_get (&C->vtaken, at);
    if (k && !cl_eq (k, d->mkey)) cl_fail ("two overloads of one name whose types' words are the same on this target:", s);
    cl_put (&C->vtaken, at, d->mkey);
  }
  return s;
}
/* a free function's name of its key: with its types where its scope has other functions of its name (a static's
   unit, cl_v_unit took the key of a lone one; an external's program, its C++ units' declarations), else plain */
static char *cl_vfree (struct cs_decl *d)
{
  char *base = cl_copy (d->name, d->nlen);
  if (d->sc != SC_STATIC && !cl_val (&C->vmany, base) && !cl_val (&C->vplain, base)) return cl_ffname (base);
  return cl_vfull (base, d);
}
/* a method's or constructor's name, as a child of its struct and in a path: its own, with its types where its class has
   overloads of it (not the one without parameters) */
static char *cl_vmeth (struct cs_decl *d)
{
  char *base;
  /* (M2 Q19: an override has its base function's name, Q5's variant name of the root it overrides) */
  if (d->mover) return cl_vmeth (d->mover);
  base = d->mkind >= 2 ? cl_structor_name (d) : cl_mbase (d);
  if (!cx_named_by_types (d)) return d->mkind >= 2 ? base : cl_ffname (base);
  return cl_vfull (base, d);
}
/* a static data member's own name (Q13): its full name's, after its class's and :: */
static char *cl_sown (struct cs_decl *d)
{
  return cl_ffname (cl_copy (d->name + d->cls->tlen + 2, d->nlen - d->cls->tlen - 2));
}
/* the name written for a key of cx_vkey (and what follows it: a unit's name of a static), 0 for another name */
static char *cl_vname_key (char *k)
{
  long i = 0, e;
  char *pre, *w;
  struct cs_decl *d;
  while (k[i] && k[i] != 1) i++;
  if (!k[i]) return 0;
  e = i;
  while (k[e] && k[e] != 2) e++;
  if (!k[e]) return 0;
  pre = cl_copy ((unsigned char *) k, e + 1);
  w = cl_get (&C->vname, pre);
  if (!w) {
    d = cl_get (&C->vdecl, pre);
    if (!d) cl_fail ("a function's key of no declaration:", cl_copy ((unsigned char *) k, i));
    if (d->cls) {
      struct cs_decl *o = d;
      while (o->mover) o = o->mover;
      /* (its own name as the class's member is written: push' on arm, where push is a word of the target, cl_vmeth's) */
      /* (its class's name as the tree has it: M struct prog::s where the class is renamed, as the methods' place is) */
      w = cl_cat3 (cl_tag (d->cls), "::", cx_named_by_types (o) ? cl_vfull (cl_mbase (o), o) : o->mkind >= 2 ? cl_mbase (o) : cl_ffname (cl_mbase (o)));
    }
    else w = cl_vfree (d);
    cl_put (&C->vname, pre, w);
  }
  if (k[e + 1]) return cl_cat (w, k + e + 1);
  return w;
}
/* (C++: a class's destructor wanted, where an object of it is made, and the constructor c (0: the class's only one)) */
static void cl_want_structors (struct cs_ty *t, struct cs_decl *c)
{
  struct cs_rec *r = cx_class_with (t, 0);
  if (!r) return;
  if (!c) {
    long i = 0, n = 0;
    while (i < r->nmeth) { if (r->meth[i]->mkind == 2) { c = r->meth[i]; n++; } i++; }
    if (n != 1) c = 0;
  }
  if (c) cl_want_m (c);
  c = cx_structor_of (r, 3);
  if (c) cl_want_m (c);
}
/* (C++, Q8's step C: a class a function takes or returns by value: its destructor and copy and move constructors in the
   tree, its fields' classes' too, so that ttpc tells a class not trivial for calls as g++ does, gen/patches/cxxabi.pl) */
static void cl_want_abi (struct cs_ty *t, int depth)
{
  struct cs_ty *c = cs_canon (t);
  struct cs_rec *r;
  struct cs_field *f;
  long i = 0;
  while (c->k == TY_ARRAY) c = cs_canon (c->to);
  if (!(c->k == TY_STRUCT || c->k == TY_UNION) || !c->rec || depth > 32) return;
  r = c->rec;
  while (i < r->nmeth) {
    struct cs_decl *m = r->meth[i];
    if (!m->mdel && m->mkey && m->body && (m->mkind == 3 || cx_is_copy_ctor (m, r))) cl_want_m (m);
    i++;
  }
  f = r->first;
  while (f) { cl_want_abi (f->t, depth + 1); f = f->nxt; }
}
static void cl_expr (struct cs_ex *n, struct cl_list *o);
/* 1 if e is a method's call (C++: its callee a method named on an object, not a constructor's) */
static int cl_mcall (struct cs_ex *e)
{
  struct cs_ex *f;
  if (e->k != E_CALL || !e->nk) return 0;
  f = e->kid[0];
  while ((f->k == E_ICE || f->k == E_PAREN) && f->nk) f = f->kid[0];
  return f->k == E_MEM && f->d && f->d->cls && f->d->mkind == 1;
}
static void cl_body (struct cs_st *cs, struct cl_list *o);
static void cl_stmt (struct cs_st *n, struct cl_list *o);
static struct node *cl_decl (struct cs_decl *v, int global, char *name);
static struct cl_list *cl_ex (struct cs_ex *e) { struct cl_list *l = cl_l (); cl_expr (e, l); return l; }
static int cl_isop (char *s)
{
  static char *ops[] = { "=", "+=", "-=", "*=", "/=", "%=", "&=", "|=", "^=", "<<=", ">>=", "||", "&&", "|", "^", "&", "==", "!=", "<", ">", "<=", ">=", "<<", ">>", "+", "-", "*", "/", "%", "!", "~", "++", "--", 0 };
  long i = 0;
  while (ops[i]) { if (cl_eq (s, ops[i])) return 1; i++; }
  return 0;
}

static int cl_prec (char *s)
{
  if (s[0] && cl_ends (s, "=") && !cl_eq (s, "==") && !cl_eq (s, "!=") && !cl_eq (s, "<=") && !cl_eq (s, ">=")) return 2;
  if (cl_eq (s, "||")) return 4;
  if (cl_eq (s, "&&")) return 6;
  if (cl_eq (s, "|")) return 8;
  if (cl_eq (s, "^")) return 10;
  if (cl_eq (s, "&")) return 12;
  if (cl_eq (s, "==") || cl_eq (s, "!=")) return 14;
  if (cl_eq (s, "<") || cl_eq (s, ">") || cl_eq (s, "<=") || cl_eq (s, ">=")) return 16;
  if (cl_eq (s, "<<") || cl_eq (s, ">>")) return 18;
  if (cl_eq (s, "+") || cl_eq (s, "-")) return 20;
  if (cl_eq (s, "*") || cl_eq (s, "/") || cl_eq (s, "%")) return 22;
  return 0;
}
static int cl_scalar_word (char *s)
{
  static char *w[] = { "char", "i8", "u8", "short", "u16", "int", "u32", "long", "u64", "float", "double", "long double", "i64", "i128", "u128", "float16", "bfloat16", "complex float16", "void", "va_list", "complex float", "complex double", "complex long double", "address", "array", 0 };
  long i = 0;
  while (w[i]) { if (cl_eq (s, w[i])) return 1; i++; }
  i = 0;
  while (cl_fix_words[i]) { if (cl_eq (s, cl_fix_words[i])) return 1; i++; }
  return C->target == 1 && (cl_eq (s, "float128") || cl_eq (s, "complex float128"));
}

/* (F-37: a vector's value that is one : group, a variable's or a temporary's: in a cast to its type, cast T : ..., since under a
   declaration a : is its items, and a vector's item list took the group's value as its first item: _mm_movemask_epi8
   (_mm_cmpeq_epi8 (x, y)) gave 24, not 15, its argument's temporary one) */
static struct node *cl_cast_node (struct cl_list *t, struct cl_list *v);
/* (F-37: cl_iv_temp's) */
static struct cl_list *cl_iv_out;
static struct cs_ex *cl_iv_top, **cl_iv_set;
static long cl_iv_n, cl_iv_count;
static void cl_vec_one (struct cs_ty *t, struct cl_list *l)
{
  struct cl_list *v;
  if (cs_kind (t) != TY_VECTOR || l->n != 1 || !cl_is (l->v[0], ":") || !l->v[0]->count) return;
  v = cl_l ();
  cl_push (v, l->v[0]);
  l->v[0] = cl_cast_node (cl_ct (t), v);
}
static void cl_item (struct cl_list *l, struct cl_list *o)
{
  if (l->n && cl_isop ((char *) l->v[0]->text) && !l->v[0]->count) { cl_push (o, cl_nl (":", l)); return; }
  cl_append (o, l);
}
static void cl_itemx (struct cs_ex *e, struct cl_list *o) { cl_item (cl_ex (e), o); }
static struct node *cl_one (struct cl_list *l) { if (l->n == 1) return l->v[0]; return cl_nl (":", l); }
/* (a node a . goes after, a cut: in a : of its own where it has a . of its own already, one cut a node, as the
   language has it; fts's FTSENT_FTS (p)->fts_compar, ((wrap *) x)->ctl)->cmp, was : / (cast ...) / x / . / ctl /
   . / cmp, and ttpc took the second . for an index, the location counter's value: 0, with -O the push slot
   (fault 60)) */
static struct node *cl_cutok (struct node *h)
{
  long i;
  for (i = 0; i < h->count; i++)
    if (!h->kids[i]->count && cl_is (h->kids[i], ".")) { struct cl_list *w = cl_l (); cl_push (w, h); return cl_nl (":", w); }
  return h;
}
static struct node *cl_atom (struct cs_ex *e) { return cl_one (cl_ex (e)); }

static char *cl_tword (struct cs_ex *e) { return cl_tword_t (e->t); }
static int cl_isq (struct cs_ex *e) { return cl_eq (cl_tword (e), cl_q128 ()); }
static int cl_isld (struct cs_ex *e) { return cl_eq (cl_tword (e), "long double"); }
static void cl_fty (char *t, long *p, long long *emin, long long *emax, char **suf, char **sp)
{
  if (cl_eq (t, "float")) { *p = 24; *emin = -149; *emax = 127; *suf = "f"; *sp = "128f"; }
  else if (cl_eq (t, "double")) { *p = 53; *emin = -1074; *emax = 1023; *suf = ""; *sp = "1024"; }
  else if (cl_eq (t, "long double") && C->target == 3) { *p = 53; *emin = -1074; *emax = 1023; *suf = ""; *sp = "1024"; }
  else if (cl_eq (t, "long double")) {
    if (C->target == 1) { *p = 64; *emin = -16445; } else { *p = 113; *emin = -16494; }
    *emax = 16383; *suf = "L"; *sp = "16384L";
  }
  else { *p = 113; *emin = -16494; *emax = 16383; *suf = "Q"; *sp = "16384Q"; }
}
static int cl_ftyp (char *t) { return t[0] != 0; }

static char *cl_lit_text (struct cs_ex *e)
{
  struct cs_buf b;
  cs_b_init (&b);
  cs_tok_bytes (e->src, &b);
  return cl_copy (b.p, b.n);
}
static char *cl_with_suffix (char *lit, char *suf)
{

  long n = cstrlen (lit);
  char *r = cl_copy ((unsigned char *) lit, n - 1);
  return cl_cat (r, suf);
}
static char *cl_hexfloat_of (struct cl_big *n, struct cl_big *d, char *tw)
{
  int isf = cl_eq (tw, "float");
  long p = isf ? 24 : 53, m = p - 1, digits = (m + 3) / 4;
  long long emin = isf ? 0 - 149 : 0 - 1074, ex, e2;
  struct cl_big *q;
  struct cs_buf b;
  char *hex;
  int lead;
  char *suf = cs_pick (isf, "f", "");
  if (cl_big_zero (n)) return cl_cat ("0x0p+0", suf);
  q = cl_ratq (n, d, p, emin, &e2);
  if (cl_big_bits (q) == p) {
    lead = 1;
    ex = e2 + m;
    q = cl_big_sub (q, cl_big_shl (cl_big_small (1), m));
    if (ex > (isf ? 127 : 1023)) cl_fail ("a constant with no hex form", 0);
  } else {
    lead = 0;
    ex = isf ? 0 - 126 : 0 - 1022;
  }
  hex = cl_hexdigits (cl_big_shl (q, 4 * digits - m), digits);
  cs_b_init (&b);
  cs_b_str (&b, "0x");
  cs_b_ll (&b, lead);
  if (hex[0]) { cs_b_byte (&b, '.'); cs_b_str (&b, hex); }
  cs_b_byte (&b, 'p');
  if (ex >= 0) cs_b_byte (&b, '+');
  cs_b_ll (&b, ex);
  cs_b_str (&b, suf);
  return cl_copy (b.p, b.n);
}
static char *cl_hexfloat (struct cs_ex *e)
{
  struct cl_big *n, *d;
  char *tw = cl_tword (e);
  if (!cl_eq (tw, "float") && !cl_eq (tw, "double")) cl_fail ("a constant of that type", 0);
  cl_lit_ratio (cl_lit_text (e), &n, &d);
  return cl_hexfloat_of (n, d, tw);
}
static char *cl_ldhexfloat (char *s)
{
  char *r;
  if (C->target == 3) r = cl_ldround (s, 53, -1074, 1023);
  else if (C->target == 1) r = cl_ldround (s, 64, -16445, 16383);
  else r = cl_ldround (s, 113, -16494, 16383);
  if (!r) cl_fail ("a long double literal past the largest", 0);
  return r;
}

static int cl_ldinside (struct cs_ex *n)
{
  long i = 0;
  char *t = cl_tword (n);
  if (cl_eq (t, "long double") || cl_eq (t, "float128")) return 1;
  while (i < n->nk) { if (cl_ldinside (n->kid[i])) return 1; i++; }
  return 0;
}
static struct cl_fv *cl_fv_new (int kind, int neg) { struct cl_fv *v = alloc (sizeof (struct cl_fv)); v->kind = kind; v->neg = neg; v->q = cl_big_small (0); return v; }
static struct cl_fv *cl_fround (struct cl_fv *v, char *t)
{
  long p;
  long long emin, emax, e;
  char *suf, *sp;
  struct cl_big *n, *d, *q;
  struct cl_fv *r;
  if (!v || !cl_ftyp (t)) return 0;
  if (v->kind != 0 || cl_big_zero (v->q)) return v;
  cl_fty (t, &p, &emin, &emax, &suf, &sp);
  if (v->e >= 0) { n = cl_big_shl (v->q, v->e); d = cl_big_small (1); } else { n = v->q; d = cl_big_shl (cl_big_small (1), 0 - v->e); }
  q = cl_ratq (n, d, p, emin, &e);
  if (!cl_big_zero (q) && e + cl_big_bits (q) - 1 > emax) return cl_fv_new (1, v->neg);
  r = cl_fv_new (0, v->neg);
  r->q = q;
  r->e = e;
  return r;
}
static struct cs_ex *cl_unwrap_ice (struct cs_ex *s) { while (s->k == E_ICE || s->k == E_PAREN) s = cl_k (s, 0); return s; }
static int cl_str_empty (struct cs_ex *s);
static struct cl_fv *cl_fold (struct cs_ex *n)
{
  int k = n->k;
  if ((k == E_PAREN || k == E_CONST) && n->nk == 1) return cl_fold (cl_k (n, 0));
  if (k == E_FLT) {
    struct cl_big *nn, *dd, *q;
    long p;
    long long emin, emax, e;
    char *suf, *sp, *t = cl_tword (n);
    struct cl_fv *r;
    cl_lit_ratio (cl_lit_text (n), &nn, &dd);
    if (cl_big_zero (nn)) return cl_fv_new (0, 0);
    if (!cl_ftyp (t)) return 0;
    cl_fty (t, &p, &emin, &emax, &suf, &sp);
    q = cl_ratq (nn, dd, p, emin, &e);
    if (!cl_big_zero (q) && e + cl_big_bits (q) - 1 > emax) return cl_fv_new (1, 0);
    r = cl_fv_new (0, 0);
    r->q = q;
    r->e = e;
    return r;
  }
  if (k == E_INT) { struct cl_fv *r = cl_fv_new (0, 0); r->q = cl_big_small ((unsigned long long) n->val); return r; }
  if (k == E_CALL) {
    struct cs_ex *f = cl_unwrap_ice (cl_k (n, 0));
    char *name = "";
    if (f->k == E_REF && f->d) name = cl_dn (f->d);
    if (n->nk == 1 && (cl_eq (name, "__builtin_huge_val") || cl_eq (name, "__builtin_huge_valf") || cl_eq (name, "__builtin_huge_vall") || cl_eq (name, "__builtin_inf") || cl_eq (name, "__builtin_inff") || cl_eq (name, "__builtin_infl"))) return cl_fv_new (1, 0);
    if (n->nk == 2 && (cl_eq (name, "__builtin_nan") || cl_eq (name, "__builtin_nanf") || cl_eq (name, "__builtin_nanl"))) {
      struct cs_ex *s = cl_unwrap_ice (cl_k (n, 1));
      if (s->k == E_STR && cl_str_empty (s)) return cl_fv_new (2, 0);
    }
    return 0;
  }
  if (k == E_ICE || k == E_CAST) {
    struct cl_fv *v;
    if (!(n->op == CK_FLOATINGCAST || n->op == CK_INTEGRALTOFLOATING || n->op == CK_NOOP) || n->nk != 1) return 0;
    v = cl_fold (cl_k (n, 0));
    if (n->op == CK_NOOP) return v;
    return cl_fround (v, cl_tword (n));
  }
  if (k == E_UN && n->nk == 1 && (cl_name_is (n, "-") || cl_name_is (n, "+"))) {
    struct cl_fv *v = cl_fold (cl_k (n, 0)), *f;
    if (!v) return 0;
    if (cl_name_is (n, "+")) return v;
    f = alloc (sizeof (struct cl_fv));
    *f = *v;
    f->neg = !v->neg;
    return f;
  }
  if (k == E_BIN && n->nk == 2 && (cl_name_is (n, "-") || cl_name_is (n, "+"))) {
    struct cl_fv *a = cl_fold (cl_k (n, 0)), *b = cl_fold (cl_k (n, 1));
    long long e;
    struct cl_big *x, *y, *z;
    int zneg;
    if (!a || !b || !cl_ftyp (cl_tword (n))) return 0;
    if (cl_name_is (n, "-")) { struct cl_fv *f = alloc (sizeof (struct cl_fv)); *f = *b; f->neg = !b->neg; b = f; }
    if (a->kind == 2) return a;
    if (b->kind == 2) return b;
    if (a->kind == 1 || b->kind == 1) {
      if (a->kind == 1 && b->kind == 1 && a->neg != b->neg) return cl_fv_new (2, 0);
      if (a->kind == 1) return a;
      return b;
    }
    e = a->e < b->e ? a->e : b->e;
    x = cl_big_shl (a->q, a->e - e);
    y = cl_big_shl (b->q, b->e - e);
    if (a->neg == b->neg) { z = cl_big_add (x, y); zneg = a->neg; }
    else if (cl_big_cmp (x, y) >= 0) { z = cl_big_sub (x, y); zneg = a->neg; }
    else { z = cl_big_sub (y, x); zneg = b->neg; }
    if (cl_big_zero (z)) return cl_fv_new (0, a->neg && b->neg);
    {
      struct cl_fv *r = cl_fv_new (0, zneg);
      r->q = z;
      r->e = e;
      return cl_fround (r, cl_tword (n));
    }
  }
  return 0;
}

static struct node *cl_femit (struct cl_fv *v, char *t)
{
  long p;
  long long emin, emax;
  char *suf, *sp, *l;
  cl_fty (t, &p, &emin, &emax, &suf, &sp);
  if (v->kind == 2) l = cl_cat ("0x1.8p+", sp);
  else if (v->kind == 1) l = cl_cat ("0x1p+", sp);
  else if (cl_big_zero (v->q)) l = cl_cat ("0x0p+0", suf);
  else {
    l = cl_qlit (v->q, v->e, emax);
    if (!l) return 0;
    l = cl_with_suffix (l, suf);
  }
  if (v->neg) { struct cl_list *x = cl_l (); cl_push (x, cl_n ("-")); cl_push (x, cl_n (l)); return cl_nl (":", x); }
  return cl_n (l);
}

static char *cl_special_float (struct cs_ex *n, struct cs_ex *t)
{
  struct cs_ex *s = n, *c;
  char *name = "", *w, *ex;
  int nan = 0;
  while (s->k == E_ICE || s->k == E_CONST || s->k == E_PAREN) s = cl_k (s, 0);
  if (s->k != E_CALL) return 0;
  c = cl_strip (cl_k (s, 0));
  if (c->k == E_REF && c->d) name = cl_dn (c->d);
  if (cl_eq (name, "__builtin_nan") || cl_eq (name, "__builtin_nanf") || cl_eq (name, "__builtin_nanl") || cl_eq (name, "__builtin_nanf128")) nan = 1;
  else if (!(cl_eq (name, "__builtin_huge_val") || cl_eq (name, "__builtin_huge_valf") || cl_eq (name, "__builtin_huge_vall") || cl_eq (name, "__builtin_huge_valf128")
             || cl_eq (name, "__builtin_inf") || cl_eq (name, "__builtin_inff") || cl_eq (name, "__builtin_infl") || cl_eq (name, "__builtin_inff128"))) return 0;
  if (nan) {
    struct cs_ex *x;
    if (s->nk != 2) return 0;
    x = cl_k (s, 1);
    while (x->k == E_ICE || x->k == E_PAREN) x = cl_k (x, 0);
    if (x->k != E_STR || !cl_str_empty (x)) return 0;
  } else if (s->nk != 1) return 0;
  w = cl_tword (t);
  if (cl_eq (w, "float")) ex = "128f";
  else if (cl_eq (w, "double")) ex = "1024";
  else if (cl_eq (w, "long double")) ex = "16384L";
  else if (cl_eq (w, "float128")) ex = "16384Q";
  else return 0;
  if (nan) return cl_cat ("0x1.8p+", ex);
  return cl_cat ("0x1p+", ex);
}
static char *cl_narrowlit (struct cs_ex *n, struct cs_ex *e)
{
  char *to, *l;
  if (e->k != E_FLT || !(cl_isld (e) || cl_eq (cl_tword (e), "float128"))) return 0;
  to = cl_tword (n);
  if (cl_eq (to, "double")) l = cl_ldround (cl_lit_text (e), 53, -1074, 1023);
  else if (cl_eq (to, "float")) l = cl_ldround (cl_lit_text (e), 24, -149, 127);
  else return 0;
  if (!l) return 0;
  if (cl_eq (to, "float")) return cl_with_suffix (l, "f");
  return cl_with_suffix (l, "");
}

struct cl_bytes { unsigned char *p; long n; int pre; };
static void cl_utf8 (struct cs_buf *b, long long c)
{
  if (c < 0x80) cs_b_byte (b, c);
  else if (c < 0x800) { cs_b_byte (b, 0xc0 | (c >> 6)); cs_b_byte (b, 0x80 | (c & 63)); }
  else if (c < 0x10000) { cs_b_byte (b, 0xe0 | (c >> 12)); cs_b_byte (b, 0x80 | ((c >> 6) & 63)); cs_b_byte (b, 0x80 | (c & 63)); }
  else { cs_b_byte (b, 0xf0 | (c >> 18)); cs_b_byte (b, 0x80 | ((c >> 12) & 63)); cs_b_byte (b, 0x80 | ((c >> 6) & 63)); cs_b_byte (b, 0x80 | (c & 63)); }
}

static void cl_str_walk (struct cs_ex *e, struct cl_bytes *r, long long **el, long *nel)
{
  struct node *n = e->src;
  int isstr = n->count && cs_is (n, "str");
  long pi = 0, np = isstr ? n->count : 1, room = 0, ne = 0;
  long long *a = 0;
  struct cs_buf out;
  int pre = 0;
  cs_b_init (&out);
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
      if (pre > 1) {
        if (ne == room) {
          long nr = room * 2 + 16, q = 0;
          long long *x = alloc (nr * sizeof (long long));
          while (q < ne) { x[q] = a[q]; q++; }
          a = x;
          room = nr;
        }
        a[ne] = c;
        ne++;
      }
      else if (esc == 0) cs_b_bytes (&out, b.p + i, m);
      else if (esc == 1) cs_b_byte (&out, c & 0xff);
      else cl_utf8 (&out, c);
      i += m;
    }
    pi++;
  }
  r->p = out.p;
  r->n = out.n;
  r->pre = pre;
  *el = a;
  *nel = ne;
}
static int cl_str_empty (struct cs_ex *s)
{
  struct cl_bytes b;
  long long *el;
  long ne;
  cl_str_walk (s, &b, &el, &ne);
  return b.n == 0 && ne == 0;
}
static int cl_int_const (struct cs_ex *n, long long *v);
static void cl_arg (struct cs_ex *a, struct cl_list *o);
/* __builtin_cpu_supports ("name") on x86_64: the number of gcc's feature
   name (i386-isas.h's names, i386-cpuinfo.h's processor_features, gcc
   16.2), which builtins-x86_64.ff.txt's __builtin_cpu_supports tests in
   libgcc's __cpu_model (below 32) or __cpu_features2; -1 for another */
static int cl_cpu_feature (struct cs_ex *a)
{
  static struct { char *n; int f; } t[] = {
  { "cmov", 0 }, { "mmx", 1 }, { "popcnt", 2 }, { "sse", 3 }, { "sse2", 4 }, { "sse3", 5 }, { "ssse3", 6 }, { "sse4.1", 7 }, { "sse4.2", 8 },
  { "avx", 9 }, { "avx2", 10 }, { "sse4a", 11 }, { "fma4", 12 }, { "xop", 13 }, { "fma", 14 }, { "avx512f", 15 }, { "bmi", 16 }, { "bmi2", 17 },
  { "aes", 18 }, { "pclmul", 19 }, { "avx512vl", 20 }, { "avx512bw", 21 }, { "avx512dq", 22 }, { "avx512cd", 23 }, { "avx512vbmi", 26 },
  { "avx512ifma", 27 }, { "avx512vpopcntdq", 30 }, { "avx512vbmi2", 31 }, { "gfni", 32 }, { "vpclmulqdq", 33 }, { "avx512vnni", 34 },
  { "avx512bitalg", 35 }, { "avx512bf16", 36 }, { "avx512vp2intersect", 37 }, { "3dnow", 38 }, { "3dnowp", 39 }, { "adx", 40 }, { "abm", 41 },
  { "cldemote", 42 }, { "clflushopt", 43 }, { "clwb", 44 }, { "clzero", 45 }, { "cmpxchg16b", 46 }, { "cmpxchg8b", 47 }, { "enqcmd", 48 },
  { "f16c", 49 }, { "fsgsbase", 50 }, { "fxsave", 51 }, { "hle", 52 }, { "ibt", 53 }, { "lahf_lm", 54 }, { "lm", 55 }, { "lwp", 56 },
  { "lzcnt", 57 }, { "movbe", 58 }, { "movdir64b", 59 }, { "movdiri", 60 }, { "mwaitx", 61 }, { "osxsave", 62 }, { "pconfig", 63 }, { "pku", 64 },
  { "prfchw", 66 }, { "ptwrite", 67 }, { "rdpid", 68 }, { "rdrnd", 69 }, { "rdseed", 70 }, { "rtm", 71 }, { "serialize", 72 }, { "sgx", 73 },
  { "sha", 74 }, { "shstk", 75 }, { "tbm", 76 }, { "tsxldtrk", 77 }, { "vaes", 78 }, { "waitpkg", 79 }, { "wbnoinvd", 80 }, { "xsave", 81 },
  { "xsavec", 82 }, { "xsaveopt", 83 }, { "xsaves", 84 }, { "amx-tile", 85 }, { "amx-int8", 86 }, { "amx-bf16", 87 }, { "uintr", 88 },
  { "hreset", 89 }, { "kl", 90 }, { "aeskle", 91 }, { "widekl", 92 }, { "avxvnni", 93 }, { "avx512fp16", 94 }, { "x86-64", 95 }, { "x86-64-v2", 96 },
  { "x86-64-v3", 97 }, { "x86-64-v4", 98 }, { "avxifma", 99 }, { "avxvnniint8", 100 }, { "avxneconvert", 101 }, { "cmpccxadd", 102 },
  { "amx-fp16", 103 }, { "prefetchi", 104 }, { "raoint", 105 }, { "amx-complex", 106 }, { "avxvnniint16", 107 }, { "sm3", 108 }, { "sha512", 109 },
  { "sm4", 110 }, { "apxf", 111 }, { "usermsr", 112 }, { "avx10.1", 114 }, { "avx10.2", 116 }, { "amx-avx512", 117 }, { "amx-tf32", 118 },
  { "amx-fp8", 120 }, { "movrs", 121 }, { "amx-movrs", 122 }, { "avx512bmm", 123 }, { 0, 0 }
  };
  struct cl_bytes b;
  long long *el;
  long ne, i = 0;
  struct cs_ex *s = cl_strip (a);
  while (s->k == E_ICE || s->k == E_PAREN) s = cl_strip (cl_k (s, 0));
  if (s->k != E_STR) return -1;
  cl_str_walk (s, &b, &el, &ne);
  if (ne) return -1;
  while (t[i].n) {
    if (cl_eq (t[i].n, cl_copy (b.p, b.n))) return t[i].f;
    i++;
  }
  return -1;
}
/* the 128-bit intrinsics of pclmul and SSE4.1 whose last argument is an
   immediate (xz's, gnulib's and coreutils' CRCs): a call of the builtin
   gcc's header has there, named with the constant (as _mm_cmpistri's):
   __builtin_ia32_pclmulqdq128 0x10 x y; 1 if it was one */
static int cl_simd_imm (char *name, struct cs_ex *n, long na, struct cl_list *o)
{
  static struct { char *mm, *b; int nargs, mul; } t[] = {
    { "_mm_clmulepi64_si128", "__builtin_ia32_pclmulqdq128", 3, 1 }, { "_mm_srli_si128", "__builtin_ia32_psrldqi128", 2, 8 },
    { "_mm_slli_si128", "__builtin_ia32_pslldqi128", 2, 8 }, { "_mm_extract_epi32", "__builtin_ia32_vec_ext_v4si", 2, 1 },
    { "_mm_extract_epi64", "__builtin_ia32_vec_ext_v2di", 2, 1 }, { "_mm_insert_epi32", "__builtin_ia32_vec_set_v4si", 3, 1 },
    { "_mm_insert_epi64", "__builtin_ia32_vec_set_v2di", 3, 1 }, { "_mm_cvtsi128_si32", "__builtin_ia32_vec_ext_v4si", 1, 0 }, { 0, 0, 0, 0 }
  };
  long i = 0, a;
  long long imm = 0;
  struct cs_buf b;
  struct cl_list *x;
  while (t[i].mm && !cl_eq (name, t[i].mm)) i++;
  if (!t[i].mm || na != t[i].nargs) return 0;
  if (t[i].mul && !cl_int_const (cl_k (n, na), &imm)) cl_fail ("an immediate that is no constant of", name);
  imm = imm * t[i].mul;
  if (imm < 0 || imm > 255) cl_fail ("an immediate out of range of", name);
  cs_b_init (&b);
  cs_b_str (&b, t[i].b);
  cs_b_str (&b, " 0x");
  if (imm >= 16) cs_b_byte (&b, "0123456789abcdef"[imm >> 4]);
  cs_b_byte (&b, "0123456789abcdef"[imm & 15]);
  x = cl_l ();
  a = 1;
  while (a < (t[i].mul ? na : na + 1)) { cl_arg (cl_k (n, a), x); a++; }
  cl_push (o, cl_nl (cl_copy (b.p, b.n), x));
  return 1;
}
/* gcc's __builtin_nans* (a signaling NaN) and __builtin_nan* with a payload ("0x1", the libm tests'): the NaN's bits
   as a literal one exponent past its type's range, its fraction the quiet bit (nan) and the payload, as gcc's real_nan:
   a signaling one of no payload has the bit below the quiet one. 0 for another call (nan (""), glibc's, stays a call)
   and for a payload in x86_64's long double (the x87's fraction is not binary128's). */
static char *cl_nan_lit (struct cs_ex *n, char *name)
{
  int sig = cl_starts (name, "__builtin_nans"), mb, digits, pad, i;
  char *w, *suf, *base;
  struct cs_ex *s;
  struct cl_bytes b;
  long long *el;
  long ne, j = 0;
  unsigned long long p = 0;
  int has = 0, rbase = 10;
  unsigned char m[32];
  struct cs_buf out;
  if (!sig && !cl_starts (name, "__builtin_nan")) return 0;
  base = sig ? name + 14 : name + 13;
  if (!(cl_eq (base, "") || cl_eq (base, "f") || cl_eq (base, "l") || cl_eq (base, "f128"))) return 0;
  if (n->nk != 2) return 0;
  s = cl_strip (cl_k (n, 1));
  while (s->k == E_ICE || s->k == E_PAREN) s = cl_strip (cl_k (s, 0));
  if (s->k != E_STR) return 0;
  cl_str_walk (s, &b, &el, &ne);
  if (ne) return 0;
  /* the payload as strtoull's base 0 reads it */
  if (b.n) {
    if (b.n > 2 && b.p[0] == '0' && (b.p[1] == 'x' || b.p[1] == 'X')) { rbase = 16; j = 2; }
    else if (b.p[0] == '0') rbase = 8;
    while (j < b.n) {
      int d = cl_digit (b.p[j]) ? b.p[j] - '0' : (b.p[j] >= 'a' && b.p[j] <= 'f') ? b.p[j] - 'a' + 10 : (b.p[j] >= 'A' && b.p[j] <= 'F') ? b.p[j] - 'A' + 10 : 99;
      if (d >= rbase) return 0;
      p = p * rbase + d;
      j++;
    }
    has = 1;
  }
  if (!sig && !has) return 0;
  w = cl_tword (n);
  if (C->target == 3 && cl_eq (w, "long double")) w = "double";
  if (cl_eq (w, "float")) { mb = 23; suf = "p+128f"; }
  else if (cl_eq (w, "double")) { mb = 52; suf = "p+1024"; }
  else if (cl_eq (w, "long double")) { if (C->target == 1 && has) return 0; mb = 112; suf = "p+16384L"; }
  else if (cl_eq (w, "float128")) { mb = 112; suf = "p+16384Q"; }
  else return 0;
  /* the fraction, mb bits, in m[] most significant bit first: the payload below the quiet bit, then the quiet bit
     (nan) or, a signaling one of no payload, the bit below it */
  i = 0;
  while (i < 32) { m[i] = 0; i++; }
  i = 0;
  while (i < 64 && i < mb - 1) { if ((p >> i) & 1) { long bit = mb - 1 - i; m[bit / 8] = m[bit / 8] | (unsigned char) (128 >> (bit % 8)); } i++; }
  {
    int any = 0;
    i = 1;
    while (i < mb) { if ((m[i / 8] >> (7 - i % 8)) & 1) any = 1; i++; }
    if (!sig) m[0] = m[0] | 128;
    else if (!any) m[0] = m[0] | 64;
  }
  /* as hex digits after 0x1., the fraction padded on the right to a whole digit */
  digits = (mb + 3) / 4;
  pad = digits * 4 - mb;
  cs_b_init (&out);
  cs_b_str (&out, "0x1.");
  i = 0;
  while (i < digits) {
    int v = 0, k = 0;
    while (k < 4) {
      long bit = i * 4 + k;
      v = v * 2;
      if (bit < mb && ((m[bit / 8] >> (7 - bit % 8)) & 1)) v = v + 1;
      k++;
    }
    cs_b_byte (&out, "0123456789abcdef"[v]);
    i++;
  }
  (void) pad;
  cs_b_str (&out, suf);
  return cl_copy (out.p, out.n);
}
static int cl_utf8_ok (unsigned char *p, long n)
{
  long i = 0;
  while (i < n) {
    unsigned char c = p[i];
    long more, j = 1;
    if (c < 0x80) { i++; continue; }
    if (c < 0xc2) return 0;
    if (c < 0xe0) more = 1; else if (c < 0xf0) more = 2; else if (c < 0xf8) more = 3; else if (c < 0xfc) more = 4; else if (c < 0xfe) more = 5; else return 0;
    if (i + more >= n + 0 && i + more > n - 1) return 0;
    while (j <= more) { if ((p[i + j] & 0xc0) != 0x80) return 0; j++; }
    /* (an overlong form is not UTF-8, as Perl's utf8::decode has it, which
       fftext and c2ff.pl read texts with: u8"\xE0\x9F\xBF", test-c8rtomb's) */
    if ((c == 0xe0 && p[i + 1] < 0xa0) || (c == 0xf0 && p[i + 1] < 0x90) || (c == 0xf8 && p[i + 1] < 0x88) || (c == 0xfc && p[i + 1] < 0x84)) return 0;
    i += more + 1;
  }
  return 1;
}

static int cl_reads_number (char *s)
{
  long i = 0;
  /* (Perl's $ takes a last newline too) */
  if (cstrlen (s) && s[cstrlen (s) - 1] == '\n') s = cl_copy ((unsigned char *) s, cstrlen (s) - 1);
  if (s[i] == '-') i++;
  if (s[i] == '0' && (s[i + 1] == 'x' || s[i + 1] == 'X')) {
    i += 2;
    if (!s[i]) return 0;
    while (s[i]) { if (!(cl_digit (s[i]) || (s[i] >= 'a' && s[i] <= 'f') || (s[i] >= 'A' && s[i] <= 'F'))) return 0; i++; }
    return 1;
  }
  if (!s[i]) return 0;
  while (s[i]) { if (!cl_digit (s[i])) return 0; i++; }
  return 1;
}

static struct cl_list *cl_pieces (unsigned char *p, long n, int array)
{
  struct cl_list *l = cl_l ();
  long i = 0;
  while (i < n) { if (p[i] == 0) return 0; i++; }
  i = 0;
  while (i < n) {
    long m = n - i;
    char *s;
    if (m > 255) m = 255;
    if (!cl_utf8_ok (p + i, m)) return 0;
    s = cl_copy (p + i, m);
    if (array && cl_reads_number (s)) return 0;
    /* (a piece ending in a colon is read as a definition, name:, not as text: coreutils expand.c's
       shortopts "it:0::1::...9::", an empty array, expand -i an invalid option) */
    if (m && s[m - 1] == ':') return 0;
    cl_push (l, cl_n (s));
    i += m;
  }
  return l;
}
static struct node *cl_num_node (long long v) { return cl_n (cl_num (v)); }

static void cl_grouped (long room, struct cl_list *items, struct cl_list *o)
{
  long i = 0;
  if (items->n <= room) { cl_append (o, items); return; }
  while (i < items->n) {
    struct node *g = cl_n ("items");
    long j = 0;
    while (j < 255 && i < items->n) { nd_add (g, items->v[i]); i++; j++; }
    cl_push (o, g);
  }
}
/* into the output, of a unit (0: the weak page) */
static void cl_out_of (struct node *n, struct cl_unit *u)
{
  if (C->out.n >= C->roomoutu) {
    long m = C->roomoutu * 2 + 256, i = 0;
    struct cl_unit **a = alloc (m * sizeof (struct cl_unit *));
    while (i < C->out.n) { a[i] = C->outu[i]; i++; }
    C->outu = a;
    C->roomoutu = m;
  }
  C->outu[C->out.n] = u;
  cl_push (&C->out, n);
}
static void cl_out (struct node *n) { cl_out_of (n, C->cu); }
static char *cl_hex_key (unsigned char *p, long n)
{
  char *h = alloc (2 * n + 1);
  long i = 0;
  while (i < n) { h[2 * i] = "0123456789abcdef"[p[i] >> 4]; h[2 * i + 1] = "0123456789abcdef"[p[i] & 15]; i++; }
  return h;
}
static struct node *cl_wide_text (struct cs_ex *n, long long *el, long ne)
{
  char *name;
  struct cl_list *t, *items = cl_l (), *o = cl_l ();
  long i = 0;
  C->nwide = C->nwide + 1;
  name = cl_cat ("wide text ", cl_num (C->nwide));
  t = cl_ct (n->t);
  while (ne > 0 && el[ne - 1] == 0) ne--;
  while (i < ne) { cl_push (items, cl_num_node (el[i])); i++; }
  /* (F-34 (A), L1: a text csema names is its unit's, no linkage: static, as the tree's own wide text 1 is not another
     library folder's) */
  if (!T->cxx) cl_push (o, cl_n ("static"));
  cl_append (o, t);
  cl_grouped (255 - o->n, items, o);
  cl_out (cl_nl (cl_cat (name, ":"), o));
  return cl_n1 ("address", cl_n1 (name, cl_n ("0")));
}

static void cl_string_bytes (unsigned char *p, long n, struct cl_list *o)
{
  struct cl_list *pc = 0;
  char *s = cl_copy (p, n);
  int hasnul = 0, tyname;
  long i = 0;
  while (i < n) { if (p[i] == 0) hasnul = 1; i++; }
  if (!hasnul && n <= 255) pc = cl_pieces (p, n, 0);
  /* (in a program, not a type's name either, the tree's or the program's: ttpc took coreutils env.c's "BLOCK", a
     struct of ptx.c's, for a compound literal of it with no items, cannot compile: (no name)) */
  tyname = C->treedefs.count && (cl_val (&C->treetypes, s) || cl_val (&C->typedefs, s));
  if (!hasnul && n <= 255 && !cl_isop (s) && !cl_eq (s, "?") && !cl_eq (s, ":") && !cl_eq (s, ".") && !cl_eq (s, "...") && !cl_eq (s, "?\n") && !cl_eq (s, ":\n") && !cl_eq (s, ".\n") && !cl_eq (s, "...\n") && !cl_val (&C->reserved, s) && !tyname && (n == 0 || pc)) {
    struct node *a = cl_n ("address");
    nd_add (a, cl_n ("char"));
    if (n == 0) nd_add (a, cl_n (""));
    else cl_add_all (a, pc);
    cl_push (o, a);
    return;
  }
  {
    char *key = cl_hex_key (p, n), *nm = cl_get (&C->text_item, key);
    if (!nm) {
      struct cl_list *c = cl_l (), *x = cl_l ();
      C->ntext = C->ntext + 1;
      nm = cl_cat ("text ", cl_num (C->ntext));
      cl_put (&C->text_item, key, nm);
      /* (over 255 bytes its items are text leaves where it has no NUL, is UTF-8 and no piece reads as a word, as an array char's in a global, the rest 0;
         else its bytes: stdio-common's bug28 has a 557110-byte format, 2185 groups of bytes, past a node's 255) */
      pc = 0;
      if (!hasnul && n > 255) pc = cl_pieces (p, n, 1);
      i = 0;
      while (pc && i < pc->n) {
        char *w = (char *) pc->v[i]->text;
        if (cl_isop (w) || cl_eq (w, "?") || cl_eq (w, ":") || cl_eq (w, ".") || cl_eq (w, "...") || cl_val (&C->reserved, w)) pc = 0;
        i++;
      }
      if (pc) cl_append (c, pc);
      else {
        i = 0;
        while (i < n) { cl_push (c, cl_num_node (p[i])); i++; }
        cl_push (c, cl_n ("0"));
      }
      /* (F-34 (A), L1: static, as a wide text) */
      if (!T->cxx) cl_push (x, cl_n ("static"));
      cl_push (x, cl_n ("array"));
      cl_push (x, cl_n ("char"));
      cl_push (x, cl_num_node (n + 1));
      cl_grouped (255 - x->n, c, x);
      cl_out (cl_nl (cl_cat (nm, ":"), x));
    }
    cl_push (o, cl_n1 ("address", cl_n1 (nm, cl_n ("0"))));
  }
}
static void cl_string_value (struct cs_ex *e, struct cl_list *o)
{
  struct cl_bytes b;
  long long *el;
  long ne;
  cl_str_walk (e, &b, &el, &ne);
  if (b.pre > 1) { cl_push (o, cl_wide_text (e, el, ne)); return; }
  cl_string_bytes (b.p, b.n, o);
}

static void cl_array_text (struct cs_ex *e, struct cl_list *o)
{
  struct cl_bytes b;
  long long *el;
  long ne, i = 0;
  struct cl_list *pc = 0;
  cl_str_walk (e, &b, &el, &ne);
  if (b.pre > 1) {
    while (ne > 0 && el[ne - 1] == 0) ne--;
    while (i < ne) { cl_push (o, cl_num_node (el[i])); i++; }
    return;
  }
  while (b.n > 0 && b.p[b.n - 1] == 0) b.n = b.n - 1;
  if (b.n == 0) return;
  if (C->in_global) pc = cl_pieces (b.p, b.n, 1);
  if (pc && pc->n) { cl_append (o, pc); return; }
  while (i < b.n) { cl_push (o, cl_num_node (b.p[i])); i++; }
}
static struct cs_ex *cl_bare_string (struct cs_ex *n)
{
  while (n->k == E_PAREN || (n->k == E_ICE && n->op != CK_ARRAYTOPOINTERDECAY)) n = cl_k (n, 0);
  if (n->k == E_STR && n->src) return n;
  return 0;
}

static struct node *cl_cast_node (struct cl_list *t, struct cl_list *v)
{
  struct cl_list *x = cl_l ();
  char *j = cl_join (t);
  if (cl_textj (j) && v->n == 1 && (!v->v[0]->count || cl_is (v->v[0], "content") || cl_is (v->v[0], "address"))) {
    struct node *h = cl_nl (":", v);
    v = cl_l ();
    cl_push (v, h);
  }
  cl_append (x, t);
  cl_append (x, v);
  return cl_nl ("cast:", x);
}
static struct node *cl_cast_w (char *w, struct cl_list *v) { struct cl_list *t = cl_l (); cl_w (t, w); return cl_cast_node (t, v); }
static void cl_operand (struct cs_ex *n, int p, int right, struct cl_list *o)
{
  struct cs_ex *s = cl_strip (n);
  struct cl_list *e = cl_ex (n);
  if ((s->k == E_BIN || s->k == E_CASS) && !cl_name_is (s, ",")) {
    int q = cl_prec (cl_name_of (s));
    if (q < p || (right && q == p && p != 2)) { cl_push (o, cl_nl (":", e)); return; }
  }
  if ((s->k == E_COND || s->k == E_BCOND) && (3 < p || (!right && 3 == p))) { cl_push (o, cl_nl (":", e)); return; }
  if (s->k == E_CLIT && e->n == 1 && e->v[0]->count && (cl_is (e->v[0], "array") || cl_is (e->v[0], "vector") || !cl_scalar_word ((char *) e->v[0]->text))) { cl_push (o, cl_nl (":", e)); return; }
  cl_append (o, e);
}

static int cl_const_val (struct cs_ex *e, long long *v)
{
  if (!e->isnull && cs_eval (e->kid[0], v)) { *v = cs_wrap (*v, e->t); return 1; }
  return 0;
}
static int cl_int_const (struct cs_ex *n, long long *v)
{
  int k = n->k;
  if (k == E_INT) { *v = n->val; return 1; }
  if (k == E_CONST && cl_const_val (n, v)) return 1;
  if (k == E_PAREN || k == E_ICE || k == E_CAST || k == E_CONST) return cl_int_const (cl_k (n, 0), v);
  if (k == E_UN) {
    long long a;
    if (cl_name_is (n, "post++") || cl_name_is (n, "post--") || !cl_int_const (cl_k (n, 0), &a)) return 0;
    if (cl_name_is (n, "-")) { *v = 0 - a; return 1; }
    if (cl_name_is (n, "~")) { *v = ~a; return 1; }
    if (cl_name_is (n, "+")) { *v = a; return 1; }
    return 0;
  }
  if (k == E_SIZEOF && cl_name_is (n, "sizeof")) {
    struct cs_ty *t = n->lhsty, *c;
    long long count = 1, z;
    if (!t) { if (!n->nk) return 0; t = n->kid[0]->t; }
    c = cs_canon (t);
    if (c->k == TY_ARRAY && c->n >= 0) { count = c->n; t = c->to; }
    z = cl_csize (t);
    if (!z) return 0;
    *v = count * z;
    return 1;
  }
  if (k == E_BIN) {
    long long a, b;
    int ha = cl_int_const (cl_k (n, 0), &a), hb = cl_int_const (cl_k (n, 1), &b);
    if (!ha || !hb) return 0;
    if (cl_name_is (n, "|")) { *v = a | b; return 1; }
    if (cl_name_is (n, "&")) { *v = a & b; return 1; }
    if (cl_name_is (n, "^")) { *v = a ^ b; return 1; }
    if (cl_name_is (n, "+")) { *v = a + b; return 1; }
    if (cl_name_is (n, "-")) { *v = a - b; return 1; }
    if (cl_name_is (n, "*")) { *v = a * b; return 1; }
    if (cl_name_is (n, "<<")) { *v = a << b; return 1; }
    if (cl_name_is (n, ">>")) { *v = a >> b; return 1; }
    if (cl_name_is (n, "/") && b) { *v = a / b; return 1; }
    return 0;
  }
  return 0;
}
static char *cl_tword_int (struct cs_ex *n) { return cl_join (cl_ct (n->t)); }
static int cl_unsigned_t (struct cs_ex *n)
{
  struct cl_list *l = cl_ct (n->t);
  char *t = (char *) l->v[0]->text;
  return (t[0] == 'u' && cl_digit (t[1])) || cl_eq (t, "char");
}
static void cl_softfp (struct cs_ex *n)
{
  int k = n->k;
  if (k == E_BIN || k == E_CASS) {
    char *op = cl_name_of (n), *base = op;
    int ld;
    if (n->nk != 2) return;
    ld = cl_isq (n->kid[0]) || cl_isq (n->kid[1]);
    if (k == E_CASS) {
      base = cl_copy ((unsigned char *) op, cstrlen (op) - 1);
      if (n->resty && cl_eq (cl_tword_t (n->resty), cl_q128 ())) ld = 1;
    }
    if (!ld) return;
    if (cl_eq (base, "+")) cl_want ("__addtf3");
    else if (cl_eq (base, "-")) cl_want ("__subtf3");
    else if (cl_eq (base, "*")) cl_want ("__multf3");
    else if (cl_eq (base, "/")) cl_want ("__divtf3");
    else if (cl_eq (base, "==")) cl_want ("__eqtf2");
    else if (cl_eq (base, "!=")) cl_want ("__netf2");
    else if (cl_eq (base, "<")) cl_want ("__lttf2");
    else if (cl_eq (base, ">")) cl_want ("__gttf2");
    else if (cl_eq (base, "<=")) cl_want ("__letf2");
    else if (cl_eq (base, ">=")) cl_want ("__getf2");
    return;
  }
  if (k == E_UN && cl_name_is (n, "-") && cl_isq (n)) { cl_want ("__negtf2"); return; }
  if (k == E_CAST || (k == E_ICE && (n->op == CK_INTEGRALTOFLOATING || n->op == CK_FLOATINGTOINTEGRAL || n->op == CK_FLOATINGCAST))) {
    char *to = cl_tword (n), *from, *q = cl_q128 ();
    if (!n->nk) return;
    from = cl_tword (n->kid[0]);
    if (cl_eq (to, from) || (!cl_eq (to, q) && !cl_eq (from, q))) return;
    if (cl_eq (to, q) && cl_eq (from, "long double")) return;
    if (cl_eq (to, "long double") && !cl_eq (q, "long double")) { cl_want ("__trunctfxf2"); return; }
    if (cl_eq (to, q)) {
      if (cl_eq (from, "float")) cl_want ("__extendsftf2");
      else if (cl_eq (from, "double")) cl_want ("__extenddftf2");
      else if (cl_unsigned_t (n->kid[0])) cl_want ("__floatunditf");
      else cl_want ("__floatditf");
    } else {
      if (cl_eq (to, "float")) cl_want ("__trunctfsf2");
      else if (cl_eq (to, "double")) cl_want ("__trunctfdf2");
      else if (cl_unsigned_t (n)) cl_want ("__fixunstfdi");
      else cl_want ("__fixtfdi");
    }
    return;
  }
  if (k == E_ICE && n->op == CK_FLOATINGTOBOOLEAN && n->nk && cl_isq (n->kid[0])) cl_want ("__netf2");
}
/* a local's or a parameter's ff name: ' after one that is also a type's name (a record's, an enum's or a
   typedef's of the unit, or a type of the tree, glibc's timeval for gnulib's struct timeval timeval[2]),
   so that a declaration of that type in its scope stays one: ttpc takes "name:" whose first child is a
   leaf naming a local for a label (localabel.pl), and t: timeval * pointer after a local timeval was one */
static int cl_tree_type (char *n);
static char *cl_lname (char *n)
{
  char *f = cl_ffname (n);
  if (cl_ends (f, "'")) return f;
  /* (C++: returned is csema's own local of a return's value, cx_locals: a local of that name is returned') */
  if (T->cxx && cl_eq (f, "returned")) return cl_cat (f, "'");
  if (cl_has (&C->rec, cl_cat ("struct ", n)) || cl_has (&C->rec, cl_cat ("union ", n)) || cl_has (&C->enumd, cl_cat ("enum ", n))
      || cl_val (&C->typedefs, n) || cl_tree_type (f)) return cl_cat (f, "'");
  return f;
}
/* a local's or a parameter's name as its declaration has it: header' for a local named header that is
   its list's first child (a block's first statement, a for's first declaration), where header: is the
   log of auto free (gen/ffown.pl), which ttpc and the hash leave out: the user's choice 13a */
static char *cl_dlname (struct cs_decl *d, char *n)
{
  if (d && d->hdrq) return "header'";
  return cl_lname (n);
}
static int cl_label_taken (char *nm)
{
  return cl_has (&C->rec, cl_cat ("struct ", nm)) || cl_has (&C->rec, cl_cat ("union ", nm)) || cl_has (&C->enumd, cl_cat ("enum ", nm)) || cl_val (&C->typedefs, nm) || cl_has (&C->var, nm) || cl_has (&C->fn, nm);
}
static char *cl_label_name (unsigned char *p, long n)
{
  char *nm = cl_copy (p, n), *f = cl_ffname (nm);
  if (cl_ends (f, "'")) return f;
  if (cl_label_taken (nm)) return cl_cat (f, "'");
  return f;
}

/* (a local one, GNU's __label__: x 1, x 2, in the order they are declared, c2ff's) */
static char *cl_label_of (unsigned char *p, long n, long k)
{
  char *nm;
  if (!k) return cl_label_name (p, n);
  nm = cl_cat3 (cl_copy (p, n), " ", cl_num (k));
  return cl_label_name ((unsigned char *) nm, cstrlen (nm));
}
static void cl_arg (struct cs_ex *a, struct cl_list *o)
{
  if (a->k == E_ICE && a->op == CK_INTEGRALCAST) {
    struct cs_ex *v = cl_k (a, 0);
    struct cl_list *to = cl_ct (a->t), *from = cl_ct (v->t);
    char *tj = cl_join (to), *fj = cl_join (from);
    if (cl_eq (fj, "u32") && (cl_eq (tj, "u64") || cl_eq (tj, "long") || cl_eq (tj, "i64"))) {
      struct cl_list *x = cl_l ();
      cl_itemx (v, x);
      cl_push (o, cl_cast_node (to, x));
      return;
    }
  }
  cl_itemx (a, o);
}
static struct cl_list *cl_args (struct cs_ex *n, long from)
{
  struct cl_list *l = cl_l ();
  long i = from;
  while (i < n->nk) { cl_arg (cl_k (n, i), l); i++; }
  return l;
}
static struct node *cl_call_node (char *name, struct cs_ex *n)
{
  return cl_nl (name, cl_args (n, 1));
}
static int cl_builtin_listed (char *name)
{
  static char *w[] = { "unreachable", "trap", "return_address", "frame_address", "extract_return_addr", "clz", "clzl", "clzll", "ctz", "ctzl", "ctzll", "popcount", "popcountl", "popcountll", "bswap16", "bswap32", "bswap64", "add_overflow", "mul_overflow", "add_overflow_p", "mul_overflow_p", "thread_pointer", "fabs", "fabsf", "fabsl", "copysign", "copysignf", "copysignl", "signbitf", "signbitl", "inff", "huge_val", "huge_valf", "huge_vall", "nan", "nanf", "nanl", "fma", "fmaf", "sqrt", "sqrtf", "ffs", "ffsl", "ffsll", 0 };
  long i = 0;
  if (!cl_starts (name, "__builtin_")) return 0;
  while (w[i]) { if (cl_eq (name + 10, w[i])) return 1; i++; }
  return 0;
}
static int cl_ovf_ok (char *name, char *sig)
{
  static char *addv[] = { "u64 u64 u64", "i128 i128 i128", "u32 u32 u32", "u32 u32 u64", "u32 u64 u64", "u64 int u32", "u64 u64 int", "int int int", "long int long", "long long long", "u64 u32 u64", "u64 int u64", "long int int", "long u64 long", "int int long", "int long int", "int long long", "u64 int long", "u64 int u8", "u64 long u64", "u32 int u64", "u32 int u32", "u64 int int", "long int u64", 0 };
  static char *mulv[] = { "u64 u64 u64", "u32 u64 u64", "u64 int u32", "int int int", "long long long", "long int long", "u64 int u64", "u64 u64 long", "int int long", "u64 long long", "u32 int u32", "u32 int u64", "u64 u32 u64", 0 };
  static char *subv[] = { "long long long", "int long int", "long int long", "i128 i128 i128", "int i128 i128", "int int int", "int long long", "u64 u64 u64", "long int int", "long long int", 0 };
  long i = 0;
  char **a = addv;
  if (cl_eq (name, "__builtin_mul_overflow")) a = mulv;
  else if (cl_eq (name, "__builtin_sub_overflow")) a = subv;
  while (a[i]) { if (cl_eq (sig, a[i])) return 1; i++; }
  if (C->target == 3) {
    if (cl_eq (name, "__builtin_mul_overflow") && (cl_eq (sig, "u32 u32 u32") || cl_eq (sig, "u32 int u32") || cl_eq (sig, "i64 int i64") || cl_eq (sig, "i64 int long") || cl_eq (sig, "u32 u32 int") || cl_eq (sig, "i64 i64 i64") || cl_eq (sig, "int int i64") || cl_eq (sig, "u32 u32 u64") || cl_eq (sig, "u64 i64 i64") || cl_eq (sig, "u32 i64 i64"))) return 1;
    if (cl_eq (name, "__builtin_add_overflow") && (cl_eq (sig, "u32 int u32") || cl_eq (sig, "int u32 int") || cl_eq (sig, "u64 u32 int") || cl_eq (sig, "i64 i64 i64") || cl_eq (sig, "i64 int i64") || cl_eq (sig, "u32 int int") || cl_eq (sig, "int int i64") || cl_eq (sig, "i64 int int") || cl_eq (sig, "int i64 i64") || cl_eq (sig, "int i64 int") || cl_eq (sig, "i64 u32 i64") || cl_eq (sig, "u64 i64 u64") || cl_eq (sig, "u64 int i64") || cl_eq (sig, "i64 int long") || cl_eq (sig, "i64 int u32"))) return 1;
    if (cl_eq (name, "__builtin_sub_overflow") && (cl_eq (sig, "i64 i64 i64") || cl_eq (sig, "int i64 i64") || cl_eq (sig, "u32 u32 u32") || cl_eq (sig, "i64 i64 long") || cl_eq (sig, "int long i64") || cl_eq (sig, "i64 int i64") || cl_eq (sig, "i64 int int") || cl_eq (sig, "int i64 int") || cl_eq (sig, "i64 i64 int"))) return 1;
  }
  return 0;
}
static int cl_pure (struct cs_ex *n)
{
  long i = 0;
  if (n->k == E_CALL || n->k == E_CASS || n->k == E_STMTX) return 0;
  if (n->k == E_BIN && cl_name_is (n, "=")) return 0;
  if (n->k == E_UN && (cl_name_is (n, "++") || cl_name_is (n, "--") || cl_name_is (n, "post++") || cl_name_is (n, "post--"))) return 0;
  while (i < n->nk) { if (!cl_pure (n->kid[i])) return 0; i++; }
  return 1;
}
/* does a value compute in floating point: an operator or a conversion of a float, not a variable's value alone? */
static int cl_fp_computes (struct cs_ex *n)
{
  long i = 0;
  if (n->k == E_BIN || n->k == E_UN) {
    int k = n->t ? cs_kind (n->t) : 0;
    if (k == TY_FLOAT || k == TY_DOUBLE || k == TY_LDOUBLE || k == TY_FLOAT128 || k == TY_FLOAT16) return 1;
  }
  if ((n->k == E_CAST || n->k == E_ICE) && (n->op == CK_FLOATINGCAST || n->op == CK_INTEGRALTOFLOATING || n->op == CK_FLOATINGTOINTEGRAL || n->op == CK_FLOATINGTOBOOLEAN)) return 1;
  while (i < n->nk) { if (cl_fp_computes (n->kid[i])) return 1; i++; }
  return 0;
}
static void cl_init (struct cs_ex *n, struct cl_list *o);
static int cl_anon_union_init (struct cs_ex *n)
{
  long i = 0;
  struct cs_ty *c;
  if (n->k != E_INIT) return 0;
  c = cs_canon (n->t);
  if (c->k == TY_UNION && !c->rec->tag && !c->rec->td) return 1;
  while (i < n->nk) { if (cl_anon_union_init (n->kid[i])) return 1; i++; }
  return 0;
}
static int cl_const_init (struct cs_ex *n)
{
  long long v;
  struct cs_ex *s;
  if (n->k == E_INIT) {
    long i = 0;
    while (i < n->nk) { if (!cl_const_init (cl_k (n, i))) return 0; i++; }
    return 1;
  }
  if (n->k == E_IVI || cl_int_const (n, &v)) return 1;
  s = cl_strip (n);
  return s->k == E_REF && s->d && s->d->k == DK_ENUMC;
}
static void cl_atomic (struct cs_ex *n, struct cl_list *o)
{
  char *a = cl_name_of (n);
  struct cs_ex *p = cl_k (n, 0), *ord = cl_k (n, 1);
  struct cl_list *x = cl_l ();
  char *name = 0;
  if (cl_eq (a, "__atomic_exchange_n")) {
    name = cl_cat ("__atomic_exchange_", cl_num (cl_csize (n->t)));
    cl_itemx (p, x); cl_itemx (cl_k (n, 2), x); cl_itemx (ord, x);
  } else if (cl_eq (a, "__atomic_load_n")) {
    name = cl_cat ("__atomic_load_", cl_num (cl_csize (n->t)));
    cl_itemx (p, x); cl_itemx (ord, x);
  } else if (cl_eq (a, "__atomic_store_n")) {
    name = cl_cat ("__atomic_store_", cl_num (cl_csize (cl_k (n, 2)->t)));
    cl_itemx (p, x); cl_itemx (cl_k (n, 2), x); cl_itemx (ord, x);
  } else if (cl_eq (a, "__atomic_load") || cl_eq (a, "__atomic_store")) {
    struct cs_ty *pc = cs_canon (p->t);
    struct node *sz = cl_n ("sizeof");
    if (pc->k != TY_PTR) cl_fail ("an atomic of no pointer", a);
    cl_add_all (sz, cl_ct (pc->to));
    name = a;
    cl_push (x, sz);
    cl_itemx (p, x); cl_itemx (cl_k (n, 2), x); cl_itemx (ord, x);
  } else if (cl_eq (a, "__atomic_exchange")) {
    /* (gcc's generic exchange, by address: stdatomic.h's atomic_exchange_explicit, of curl's atomic_bool
       in curl_simple_lock_lock; its kids the pointer, the order, the value's address and the result's:
       of a value of 1, 2, 4 or 8 bytes, *ret = __atomic_exchange_n (p, *val, order), as gcc expands it,
       through the _n form above) */
    struct cs_ty *pc = cs_canon (p->t), *vt;
    struct cs_ex *val = cl_k (n, 2), *ret = cl_k (n, 3), *dv, *dr, *xn, *as;
    long sz;
    if (pc->k != TY_PTR) cl_fail ("an atomic of no pointer", a);
    vt = cs_unqual (pc->to);
    if (cs_kind (vt) == TY_ATOMIC) vt = cs_unqual (cs_canon (vt)->to);
    sz = cl_csize (vt);
    if (!(cs_is_int (vt) || cs_is_ptr (vt)) || (sz != 1 && sz != 2 && sz != 4 && sz != 8)) cl_fail ("the atomic of that size", a);
    dv = cs_named (cs_mk1 (E_UN, cs_canon (val->t)->to, 1, val), "*");
    dv = cs_ice (dv, vt, CK_LVALUETORVALUE);
    xn = cs_named (cs_mk (E_ATOMIC, vt, 0), "__atomic_exchange_n");
    cs_add (xn, p); cs_add (xn, ord); cs_add (xn, dv);
    dr = cs_named (cs_mk1 (E_UN, cs_canon (ret->t)->to, 1, ret), "*");
    as = cs_named (cs_mk (E_BIN, vt, 0), "=");
    cs_add (as, dr); cs_add (as, xn);
    cl_expr (as, o);
    return;
  } else if (cl_eq (a, "__atomic_compare_exchange_n")) {

    name = cl_cat ("__atomic_compare_exchange_", cl_num (cl_csize (cl_k (n, 4)->t)));
    cl_itemx (p, x); cl_itemx (cl_k (n, 2), x); cl_itemx (cl_k (n, 4), x); cl_itemx (ord, x); cl_itemx (cl_k (n, 3), x);
  } else if (cl_starts (a, "__atomic_fetch_") || (cl_starts (a, "__atomic_") && cl_ends (a, "_fetch"))) {
    name = cl_cat3 (a, "_", cl_num (cl_csize (n->t)));
    cl_itemx (p, x); cl_itemx (cl_k (n, 2), x); cl_itemx (ord, x);
  } else cl_fail ("the atomic", a);
  cl_push (o, cl_nl (name, x));
}
static void cl_syscall (struct cs_st *cs, struct cl_list *o, int *found);
static char *cl_unit_label (void);

static int cl_spelled_rec (struct cs_ty *t)
{
  struct cs_buf b, in;
  char *s;
  struct cs_ty *c = cs_canon (t);

  if ((c->k == TY_STRUCT || c->k == TY_UNION) && !c->rec->tag && c->rec->td) return 0;
  cs_b_init (&b);
  cs_b_init (&in);
  cs_p_type (&b, c, &in, 1);
  s = cl_copy (b.p, b.n);
  while (cl_starts (s, "const ") || cl_starts (s, "volatile ")) { if (s[0] == 'c') s = s + 6; else s = s + 9; }
  return cl_starts (s, "struct ") || cl_starts (s, "union ");
}

/* a type's spelling less its const and volatile (c2ff.pl's $bare) */
static char *cl_bare (struct cs_ty *t)
{
  char *s = cl_td_key (t);
  struct cs_buf b;
  long i = 0;
  cs_b_init (&b);
  while (s[i]) {
    int st = i == 0 || !(cl_alpha (s[i - 1]) || cl_digit (s[i - 1]));
    if (st && cl_starts (s + i, "const ")) { i = i + 6; while (s[i] == ' ') i++; continue; }
    if (st && cl_starts (s + i, "volatile ")) { i = i + 9; while (s[i] == ' ') i++; continue; }
    cs_b_byte (&b, s[i]);
    i++;
  }
  return cl_copy (b.p, b.n);
}
static int cl_isf_word (char *s) { return cl_eq (s, "float") || cl_eq (s, "double") || cl_eq (s, "long double"); }
/* gcc's __builtin_tgmath (tgmath.h's): its functions, then the arguments; the
   call is the one of the function of the type of the arguments that differ in
   type between the functions (float, double, else long double; an integer is
   a double). clang-prelude.h declares it without parameters, so a float
   argument was made a double: the call made again, of the chosen function,
   with the arguments' own values converted to its parameters. */
static struct cs_ex *cl_tgmath (struct cs_ex *n)
{
  struct cs_ex *f[32], *e, *arg1;
  struct cs_ty *ft[32], *fc;
  long na = n->nk - 1, i = 1, nf = 0, nv, r = 0, cx0 = -1;
  int cxa = 0;
  while (i <= na) {
    struct cs_ex *s = cl_strip (cl_k (n, i));
    char *spelt;
    struct cs_buf b;
    if (s->k != E_REF) break;
    cs_b_init (&b);
    cs_p_ty (&b, s->t, 1);
    spelt = cl_copy (b.p, b.n);
    {
      long q = 0;
      int paren = 0;
      while (spelt[q]) { if (spelt[q] == '(') paren = 1; q++; }
      if (!paren) break;
    }
    if (nf < 32) { f[nf] = cl_k (n, i); ft[nf] = cs_canon (s->t); }
    nf++;
    i++;
  }
  nv = na - nf;
  if (nf < 3 || nv <= 0) cl_fail ("__builtin_tgmath without functions and arguments", 0);
  if (nf > 32) cl_fail ("__builtin_tgmath of more than 32 functions", 0);
  /* (the float, double and long double functions by their results, or three of one result, ilogb's int, lrint's long,
     in that order as tgmath.h names them) */
  if (ft[0]->k != TY_FUNC || ft[1]->k != TY_FUNC || ft[2]->k != TY_FUNC || ft[0]->np != nv || ft[1]->np != nv
      || !((cs_kind (ft[0]->to) == TY_FLOAT && cs_kind (ft[1]->to) == TY_DOUBLE && cs_kind (ft[2]->to) == TY_LDOUBLE)
           || (cs_kind (ft[0]->to) == cs_kind (ft[1]->to) && cs_kind (ft[1]->to) == cs_kind (ft[2]->to) && cs_kind (ft[0]->to) != TY_FLOAT && cs_kind (ft[0]->to) != TY_DOUBLE && cs_kind (ft[0]->to) != TY_LDOUBLE)))
    cl_fail ("__builtin_tgmath of other functions than of float, double, long double", 0);
  {
    struct cs_ex **v = alloc ((nv + 1) * sizeof (struct cs_ex *));
    long q = 0;
    while (q < nv) {
      struct cs_ex *a = cl_k (n, nf + 1 + q);
      while (a->k == E_ICE && a->op == CK_FLOATINGCAST && cl_eq (cl_bare (cl_k (a, 0)->t), "float")) a = cl_k (a, 0);
      v[q] = a;
      q++;
    }
    q = 0;
    while (q < nv) {
      if (!cl_eq (cl_td_key (ft[0]->ps[q]), cl_td_key (ft[1]->ps[q]))) {
        char *t = cl_bare (v[q]->t);
        long rk = 1;
        /* (a complex argument by its parts' type, and the complex function, cs_x.c's choice) */
        if (cs_kind (v[q]->t) == TY_COMPLEX) { cxa = 1; t = cl_bare (cs_canon (v[q]->t)->to); }
        if (cl_eq (t, "float")) rk = 0;
        else if (cl_eq (t, "long double")) rk = 2;
        if (rk > r) r = rk;
      }
      q++;
    }
    /* (the real functions, then the complex ones: the first that takes a complex parameter, then as many on
       as the real one; six of tgmath.h's, or sixteen with the _FloatN ones: test-tgmath's ccos (dz) took cos) */
    {
      long k, p;
      for (k = 0; k < nf && cx0 < 0; k++) for (p = 0; p < ft[k]->np; p++) if (cs_canon (ft[k]->ps[p])->k == TY_COMPLEX) cx0 = k;
    }
    if (cxa && cx0 >= 0) r = cx0 + r;
    if (cxa && cx0 >= 0 && (r >= nf || ft[r]->k != TY_FUNC)) cl_fail ("__builtin_tgmath of a complex argument and no complex function", 0);
    fc = ft[r];
    e = cs_mk (E_CALL, fc->to, 0);
    cs_add (e, f[r]);
    q = 0;
    while (q < nv) {
      char *from = cl_bare (v[q]->t), *to = cl_td_key (fc->ps[q]);
      struct cs_ty *pt = cs_canon (fc->ps[q]);
      if (cl_eq (from, to)) arg1 = v[q];
      else if (pt->k == TY_COMPLEX) {
        /* (to a complex parameter: a complex argument's parts converted, a real one converted to the parts'
           type, then to the complex type) */
        if (cs_kind (v[q]->t) == TY_COMPLEX) arg1 = cs_ice (v[q], fc->ps[q], CK_FLOATINGCOMPLEXCAST);
        else {
          struct cs_ex *re = v[q];
          if (!cl_eq (from, cl_bare (pt->to))) re = cs_ice (v[q], pt->to, cs_is_flt (v[q]->t) ? CK_FLOATINGCAST : CK_INTEGRALTOFLOATING);
          arg1 = cs_ice (re, fc->ps[q], CK_FLOATINGREALTOCOMPLEX);
        }
      }
      else if (cl_isf_word (to)) arg1 = cs_ice (v[q], fc->ps[q], cl_isf_word (from) ? CK_FLOATINGCAST : CK_INTEGRALTOFLOATING);
      else arg1 = cs_ice (v[q], fc->ps[q], CK_INTEGRALCAST);
      cs_add (e, arg1);
      q++;
    }
  }
  return e;
}
static void cl_expr (struct cs_ex *n, struct cl_list *o);
static void cl_place (long off, char **file, long *line, int *found);
static void cl_flat_layers (struct node *n, struct cl_list *o);
static struct node *cl_copy_tree (struct node *n);
static char *cl_txt (struct node *n);
static int cl_ends_colon (char *s);
static char *cl_no_colon (char *s);
/* the count of parameters of a function of the tree (--index), -1 if it has none to compare: variadic, asm, not found */
/* (F-34 (A), L1: a tree definition's static mark, first under its name, off, as ttpc takes it off: the -I tree's function
   read as before, its parameters and its type first) */
static void cl_tree_unmark (struct cl_list *k)
{
  long i = 0;
  if (k->n < 2 || !cl_leaf (k->v[0]) || !cl_is (k->v[0], "static")) return;
  while (i + 1 < k->n) { k->v[i] = k->v[i + 1]; i++; }
  k->n = k->n - 1;
}
static long cl_tree_nparams (char *name)
{
  int hop = 0;
  while (hop < 8) {
    char *f = cl_get (&C->treefile, name);
    struct cl_map *pg;
    struct node *d;
    struct cl_list *k;
    long i = 0, c = 0;
    if (!f) return -1;
    pg = cl_get (&C->treepage, f);
    if (!pg) {
      struct cs_buf b;
      long n, at = cstrlen (C->indexf), r = 0;
      unsigned char *p;
      struct node *root;
      cs_b_init (&b);
      while (at > 0 && C->indexf[at - 1] != '/') at--;
      cs_b_bytes (&b, (unsigned char *) C->indexf, at);
      cs_b_str (&b, f);
      p = cp_file (cl_copy (b.p, b.n), &n);
      root = cl_copy_tree (cp_read_ff (p, n));
      pg = alloc (sizeof *pg);
      pg->tab = 0;
      pg->count = 0;
      while (r < root->count) {
        if (cl_ends_colon (cl_txt (root->kids[r]))) {
          struct cl_list *y = cl_l ();
          long j = 0;
          cl_flat_layers (root->kids[r], y);
          while (j < y->n) { cl_put (pg, cl_no_colon (cl_txt (y->v[j])), y->v[j]); j++; }
        }
        r++;
      }
      cl_put (&C->treepage, f, pg);
    }
    d = cl_get (pg, name);
    if (!d) return -1;
    k = cl_l ();
    cl_flat_layers (d, k);
    cl_tree_unmark (k);
    if (k->n && cl_is (k->v[0], "asm")) return -1;
    if (k->n == 2 && cl_is (k->v[0], "alias")) { name = cl_txt (k->v[1]); hop++; continue; }
    while (i < k->n && !cl_ends_colon (cl_txt (k->v[i]))) i++;
    while (i < k->n) {
      if (cl_is (k->v[i], "...")) return -1;
      if (!cl_ends_colon (cl_txt (k->v[i]))) break;
      c++;
      i++;
    }
    return c;
  }
  return -1;
}
/* does this unit's own declaration of a function of the tree, in a .c (glibc's
   headers agree with glibc's definitions), pass another count of arguments
   than the tree's definition takes? Reads the definition's file only then */
static int cl_own_proto_differs (struct cs_decl *d, char *name, long nargs)
{
  struct cs_decl *x = d;
  int own = 0;
  long np;
  /* (the tree's name: syscall' for syscall, a word of ttpc's) */
  name = cl_ffname (name);
  if (!C->treedefs.count || !cl_val (&C->treedefs, name) || cl_has (&C->fn, name)) return 0;
  /* (a variadic declaration of a tree's function of fixed parameters: glibc's syscall (long, ...), riscv64's
     syscall.c of 7 longs, which xz's sandbox calls with 3 to 5: as the unit declared it, through a pointer) */
  {
    struct cs_ty *f = cs_canon (d->t);
    if (f->k == TY_FUNC && f->var) { np = cl_tree_nparams (name); if (np >= 0 && np != nargs) return 1; }
  }
  while (x) {
    if (!x->hasbody && !x->local) {
      char *f;
      long ln, m;
      int found;
      cl_place (x->off, &f, &ln, &found);
      if (found) { m = cstrlen (f); if (m > 2 && f[m - 2] == '.' && f[m - 1] == 'c') own = 1; }
    }
    x = x->prev;
  }
  if (!own) return 0;
  np = cl_tree_nparams (name);
  return np >= 0 && np != nargs;
}
/* the definition of a function of the tree (--index), past its aliases (imaxdiv of ldiv), its children flat; 0 if none */
static struct cl_list *cl_tree_def (char *name)
{
  int hop = 0;
  while (hop < 8) {
    char *f = cl_get (&C->treefile, name);
    struct cl_map *pg;
    struct node *d;
    struct cl_list *k;
    if (!f) return 0;
    /* (the page, read by cl_tree_nparams, which caches it) */
    if (!cl_get (&C->treepage, f)) (void) cl_tree_nparams (name);
    pg = cl_get (&C->treepage, f);
    if (!pg) return 0;
    d = cl_get (pg, name);
    if (!d) return 0;
    k = cl_l ();
    cl_flat_layers (d, k);
    cl_tree_unmark (k);
    if (k->n == 2 && cl_is (k->v[0], "alias")) { name = cl_txt (k->v[1]); hop++; continue; }
    return k;
  }
  return 0;
}
/* (F-34 (A), L1) a name the tree defines with linkage: not one whose definition there has static first, its folder's own,
   as a gnu_inline body of glibc's headers is (__find_specmb, the _mm_ intrinsics) */
static int cl_tree_plain (char *name)
{
  char *nm = cl_ffname (name), *f;
  struct cl_map *pg;
  struct node *d;
  struct cl_list *k;
  if (!C->treedefs.count || !cl_val (&C->treedefs, nm)) return 0;
  f = cl_get (&C->treefile, nm);
  if (!f) return 1;
  if (!cl_get (&C->treepage, f)) (void) cl_tree_nparams (nm);
  pg = cl_get (&C->treepage, f);
  d = pg ? cl_get (pg, nm) : 0;
  if (!d) return 1;
  k = cl_l ();
  cl_flat_layers (d, k);
  return !(k->n > 1 && cl_leaf (k->v[0]) && cl_is (k->v[0], "static"));
}
/* a record's name without prog and its kind word: what the tree would call the same C record */
static char *cl_rc_base (char *nm)
{
  long k = cstrlen (nm), j;
  if (k > 5 && cl_ends (nm, " prog")) { nm = cl_copy ((unsigned char *) nm, k - 5); k = k - 5; }
  j = k;
  while (j > 0 && nm[j - 1] != ' ') j--;
  if (j > 0 && (cl_eq (nm + j, "struct") || cl_eq (nm + j, "union"))) nm = cl_copy ((unsigned char *) nm, j - 1);
  return nm;
}
/* (b), the master's (2026-11-28): a value of a record passed between the program and a function of its tree where
   the program's C declaration gives another record than the tree's definition (glibc's imaxdiv, an alias of ldiv,
   returns ldiv_t into the program's imaxdiv_t): copied through a temporary of the other's type, a statement
   expression : / t1: / from / value / t2: / to / (: / (cast / to / * pointer) / t1 / & address) / * pointer / t2
   (in the words of now).
   Only where both are records of the same layout (cl_tree_types compares them at the end; another layout stops
   csema); what the tree calls the same record (div_t, div_t struct prog) cl_tree_types renames instead */
static long cl_rc_count;
static struct node *cl_rc_copy (struct cl_list *v, struct cl_list *from, struct cl_list *to)
{
  struct cl_list *g = cl_l (), *x = cl_l (), *y = cl_l (), *c = cl_l (), *z = cl_l ();
  char *a, *b;
  cl_rc_count = cl_rc_count + 1;
  a = cl_cat ("__rc_", cl_num (2 * cl_rc_count));
  b = cl_cat ("__rc_", cl_num (2 * cl_rc_count + 1));
  cl_append (x, from);
  cl_append (x, v);
  cl_push (g, cl_nl (cl_cat (a, ":"), x));
  /* (in the words of before, as all of csema's output until cl_newwords: content / (cast / address to) / address a) */
  cl_push (c, cl_n ("address"));
  cl_append (c, to);
  cl_push (z, cl_n1 ("address", cl_n (a)));
  cl_append (y, to);
  cl_push (y, cl_n1 ("content", cl_cast_node (c, z)));
  cl_push (g, cl_nl (cl_cat (b, ":"), y));
  cl_push (g, cl_n (b));
  cl_push (&C->rcpairs, cl_n (cl_join (from)));
  cl_push (&C->rcpairs, cl_n (cl_join (to)));
  return cl_nl (":", g);
}
/* the tree's record a type run of its definition names by value (a leaf of a record of types.ff), else 0 */
static char *cl_rc_tree_rec (struct node *t, struct node *next)
{
  char *nm;
  if (!t || t->count) return 0;
  nm = cl_txt (t);
  if (!cl_get (&C->treerecn, nm)) return 0;
  /* (a pointer to it, the tree's words of now: the word built, as a literal of them would stop c2ff's newwords) */
  if (next && cl_is (next, cl_cat ("* ", "pointer"))) return 0;
  return nm;
}
/* the program's record type of a value (a struct or union by value), else 0 */
static struct cl_list *cl_rc_prog_rec (struct cs_ty *t)
{
  int k;
  if (!t) return 0;
  k = cs_kind (t);
  if (k != TY_STRUCT && k != TY_UNION) return 0;
  return cl_ct (t);
}
/* two record types of one layout: their sizes, and each field's (named or a bitfield's) place and size, in order */
static int cl_cs_same_layout (struct cs_ty *a, struct cs_ty *b)
{
  struct cs_ty *x = cs_canon (a), *y = cs_canon (b);
  struct cs_field *f, *g;
  if ((x->k != TY_STRUCT && x->k != TY_UNION) || x->k != y->k) return 0;
  if (cs_ty_size (x) != cs_ty_size (y)) return 0;
  cs_layout (x->rec);
  cs_layout (y->rec);
  f = x->rec->first;
  g = y->rec->first;
  while (f || g) {
    while (f && !f->name && f->width < 0) f = f->nxt;
    while (g && !g->name && g->width < 0) g = g->nxt;
    if (!f || !g) return !f && !g;
    if (f->off != g->off || f->width != g->width) return 0;
    if (f->width < 0 && cs_ty_size (f->t) != cs_ty_size (g->t)) return 0;
    f = f->nxt;
    g = g->nxt;
  }
  return 1;
}
/* a call of a function of the tree, its arguments and value copied where (b) needs it */
static struct node *cl_rc_call (char *sn, char *name, struct cs_ex *n)
{
  struct cl_list *def, *args = cl_l (), *pt = 0;
  struct node *call;
  char *tr = 0;
  long i = 0, p = 0;
  /* (a program's function defined with another record by value than the caller declares it: arm's support
     timespec-sub-time64.c's struct __timespec64 timespec_sub_time64, which a -time64 test calls as timespec_sub
     returning its struct timespec, of 64 bits there: the value copied through a temporary, as (b)) */
  if (C->program && cl_has (&C->fn, name)) {
    struct cs_decl *fd = cl_get (&C->fn, name);
    struct cs_ty *ft = fd ? cs_canon (fd->t) : 0;
    if (ft && ft->k == TY_FUNC && ft->to) {
      struct cl_list *pc = cl_rc_prog_rec (n->t), *dc = cl_rc_prog_rec (ft->to);
      if (pc && dc && !cl_eq (cl_join (pc), cl_join (dc))) {
        struct cl_list *v = cl_l ();
        struct node *r;
        cl_push (v, cl_nl (sn, cl_args (n, 1)));
        r = cl_rc_copy (v, dc, pc);
        /* (both records C's, of one layout by their fields' places and sizes: __int32_t tv_nsec and long
           tv_nsec are one on arm; the ff words of their fields differ, so cl_rc_check is not asked) */
        if (cl_cs_same_layout (n->t, ft->to)) C->rcpairs.n = C->rcpairs.n - 2;
        return r;
      }
    }
  }
  if (!C->program || !C->treedefs.count || cl_has (&C->fn, name)) return 0;
  def = cl_tree_def (cl_ffname (name));
  if (!def || !def->n) return 0;
  /* (its parameters: the definition's name: children, in order) */
  while (i < def->n && !cl_ends_colon (cl_txt (def->v[i]))) i++;
  if (i > 0) tr = cl_rc_tree_rec (def->v[0], def->n > 1 ? def->v[1] : 0);
  {
    long a = 1;
    while (a < n->nk) {
      struct cs_ex *e = cl_k (n, a);
      struct cl_list *v = cl_l (), *pr = cl_rc_prog_rec (e->t);
      char *ptr = 0;
      cl_arg (e, v);
      if (i + p < def->n && cl_ends_colon (cl_txt (def->v[i + p])) && def->v[i + p]->count)
        ptr = cl_rc_tree_rec (def->v[i + p]->kids[0], def->v[i + p]->count > 1 ? def->v[i + p]->kids[1] : 0);
      if (pr && ptr && !cl_eq (cl_rc_base (cl_join (pr)), cl_rc_base (ptr))) {
        struct cl_list *tl = cl_l ();
        cl_push (tl, cl_n (ptr));
        cl_push (args, cl_rc_copy (v, pr, tl));
      } else cl_append (args, v);
      p++;
      a++;
    }
  }
  call = cl_nl (sn, args);
  pt = cl_rc_prog_rec (n->t);
  if (pt && tr && !cl_eq (cl_rc_base (cl_join (pt)), cl_rc_base (tr))) {
    struct cl_list *v = cl_l (), *tl = cl_l ();
    cl_push (v, call);
    cl_push (tl, cl_n (tr));
    return cl_rc_copy (v, tl, pt);
  }
  return call;
}
/* a function of no C (an asm function: glibc's .S, s2ff's) whose declaration returns a value that is no integer
   or pointer (a float, a double, a long double, a complex, a struct): C calls an asm function's name as a long
   (rax, a0, x0, r0), so through a pointer of the declaration's type, whose call takes its result where the
   target's ABI returns it (st0 or xmm0, fa0, d0, s0/d0 or r0 r1 ...): __powl_helper's __ieee754_expl. A
   program's: a name of its tree's asm page (--index) */
static int cl_asm_value_callee (struct cs_decl *d, char *name)
{
  struct cs_ty *f = cs_canon (d->t), *r;
  /* (not a C function: one of the units', its own name in a unit (a static), a C alias of one (sqrtl)) */
  if (d->k != DK_FUNC || f->k != TY_FUNC || cl_starts (name, "__builtin_") || cl_has (&C->fn, name) || cl_has (&C->fn, cl_own (name)) || cl_has (&C->alias, name)) return 0;
  r = cs_canon (f->to);
  if (cs_is_void (r) || cs_is_int (r) || cs_is_ptr (r)) return 0;
  /* (a program's: only with its tree's index, a name of its asm page; without one what the program does not define is
     its tree's C, as a milestone's program calls libgcc's __muldc3) */
  if (C->program) {
    char *tf;
    if (!C->treedefs.count) return 0;
    tf = cl_get (&C->treefile, cl_ffname (name));
    if (!tf || !cl_starts (tf, "asm")) return 0;
  }
  return 1;
}
/* a weak reference: a name the unit (of the definition being translated)
   declares weak and does not define; written weak / name, which pulls
   nothing in (ttpc: the definition's address if something else reaches it, else 0) */
static int cl_wref (char *nm)
{
  return C->cu && cl_val (&C->cu->wcand, nm) && !cl_val (&C->cu->wdef, nm);
}
/* (an always_inline wrapper's call written as its body, as gcc inlines it: the fortify wrappers of bits/stdio2.h,
   sprintf's return __builtin___sprintf_chk (__s, 1, __glibc_objsize (__s), __fmt, __builtin_va_arg_pack ())): while
   its return value is translated, a reference to a parameter is the call's argument, va_arg_pack the call's
   arguments past the parameters, and __builtin_object_size sees the caller's object. Only a body of one return; an
   argument with effects goes to a temporary first (__ia_N, evaluated once, in order), as gcc's inlining evaluates it
   once; else the unit's own function is called) */
static long cl_ia_count;
struct cl_inl { struct cs_decl *fd; struct cs_ex *call; struct cl_inl *up; char **tmp; };
static struct cl_inl *cl_inl_now;
static struct cs_ex *cl_inl_arg (struct cs_ex *e)
{
  long i = 0;
  struct cs_decl *fd;
  if (!cl_inl_now || e->k != E_REF || !e->d || (e->d->k != DK_PARAM && !(e->d->k == DK_VAR && e->d->local))) return 0;
  fd = cl_inl_now->fd;
  while (i < fd->np) {
    if (fd->ps[i].nlen == e->d->nlen && i + 1 < cl_inl_now->call->nk) {
      long j = 0;
      while (j < e->d->nlen && fd->ps[i].name[j] == e->d->name[j]) j++;
      if (j == e->d->nlen) return cl_k (cl_inl_now->call, i + 1);
    }
    i++;
  }
  return 0;
}
/* the parameter's index (from 1, the call's argument), else 0 */
static long cl_inl_index (struct cs_ex *e)
{
  long i = 0;
  struct cs_decl *fd;
  if (!cl_inl_now || e->k != E_REF || !e->d || (e->d->k != DK_PARAM && !(e->d->k == DK_VAR && e->d->local))) return 0;
  fd = cl_inl_now->fd;
  while (i < fd->np) {
    if (fd->ps[i].nlen == e->d->nlen && i + 1 < cl_inl_now->call->nk) {
      long j = 0;
      while (j < e->d->nlen && fd->ps[i].name[j] == e->d->name[j]) j++;
      if (j == e->d->nlen) return i + 1;
    }
    i++;
  }
  return 0;
}
static struct cs_ex *cl_inl_arg_of (struct cl_inl *in, struct cs_ex *e)
{
  struct cl_inl *up = cl_inl_now;
  struct cs_ex *a;
  cl_inl_now = in;
  a = cl_inl_arg (e);
  cl_inl_now = up;
  return a;
}
/* the one return statement of a function's body, else 0; of a function of no value, its one expression statement
   (glibc's fortified bcopy, bzero, explicit_bzero: (void) __builtin___memmove_chk (...), whose object size is the
   caller's argument's only where it is inlined) */
static struct cs_st *cl_only_return (struct cs_decl *d)
{
  struct cs_st *b = d->body, *r = 0;
  struct cs_ty *ft = cs_canon (d->t);
  int novalue = ft->k == TY_FUNC && ft->to && cs_canon (ft->to)->k == TY_VOID;
  long i = 0;
  if (!b) return 0;
  if (b->k == S_RETURN) return b->e ? b : 0;
  if (novalue && b->k == S_EXPR) return b->e ? b : 0;
  if (b->k != S_BLOCK) return 0;
  while (i < b->nk) {
    struct cs_st *x = b->kid[i];
    if (x->k == S_NULL) { i++; continue; }
    if (!(x->k == S_RETURN || (novalue && x->k == S_EXPR)) || !x->e || r) return 0;
    r = x;
    i++;
  }
  return r;
}
/* (a wrapper's body of more than one return, as one value: glibc's inet_pton, wcscpy, fgets, read, realpath, whose
   size_t sz = __glibc_objsize (p) and if (...) return ...; are the caller's object's only where they are inlined: debug's
   tst-fortify at level 1 wrote a 16-byte address into a char[2], over the next local, where gcc's __chk_fail stops it.
   Declarations, expressions and ifs, every path ending in a return: an if whose branch returns is a ? : of the rest
   down each branch, the rest written in each, the statements before it a statement expression around it. Not a loop,
   a switch, a label, a static or extern, a call of an error attribute's function (fcntl2.h's open:
   __open_too_many_args) nor va_arg_pack_len) */
static int cl_inl_ex_ok (struct cs_ex *e)
{
  long i = 0;
  if (!e) return 1;
  if (e->k == E_STMTX) return 0;
  if (e->k == E_CALL) {
    struct cs_ex *c = cl_strip (cl_k (e, 0));
    if (c->k == E_REF && c->d) {
      if (c->d->sp && c->d->sp->err) return 0;
      if (cl_eq (cl_dn (c->d), "__builtin_va_arg_pack_len")) return 0;
    }
  }
  while (i < e->nk) { if (!cl_inl_ex_ok (e->kid[i])) return 0; i++; }
  return 1;
}
/* (__builtin_constant_p's answer: 1 of a literal, and of __builtin_object_size or __builtin_dynamic_object_size,
   which csema folds to a number (glibc's __glibc_safe_or_unknown_len: __builtin_constant_p (__osz) && __osz ==
   (size_t) -1 calls the plain function where the size is not known; else the _chk one was called with (size_t) -1 /
   sizeof (wchar_t), and debug's tst-fortify, mbsrtowcs (NULL, &cp, (size_t) -1, &s), Bug 29030's, failed its check);
   0 of anything else) */
static int cl_bcp (struct cs_ex *a)
{
  a = cl_strip (a);
  if (a->k == E_INT || a->k == E_CHR) return 1;
  while (a->k == E_PAREN || a->k == E_ICE || a->k == E_CAST) a = cl_k (a, 0);
  if (a->k == E_CALL) {
    struct cs_ex *c = cl_strip (cl_k (a, 0));
    if (c->k == E_REF && c->d && (cl_eq (cl_dn (c->d), "__builtin_object_size") || cl_eq (cl_dn (c->d), "__builtin_dynamic_object_size"))) return 1;
  }
  return 0;
}
/* (a condition csema writes as 0: __builtin_constant_p of other than a literal, as cl_call's, and && of it: the
   branch of stdio2.h's fread_unlocked under __builtin_constant_p (__size) && ..., a loop, is never taken) */
static int cl_inl_false (struct cs_ex *e)
{
  e = cl_strip (e);
  while (e->k == E_PAREN || e->k == E_ICE || e->k == E_CAST) e = cl_strip (cl_k (e, 0));
  if (e->k == E_BIN && e->nk == 2 && cl_name_is (e, "&&")) return cl_inl_false (cl_k (e, 0)) || (cl_pure (cl_k (e, 0)) && cl_inl_false (cl_k (e, 1)));
  if (e->k == E_CALL && e->nk == 2) {
    struct cs_ex *c = cl_strip (cl_k (e, 0)), *a = cl_strip (cl_k (e, 1));
    if (c->k == E_REF && c->d && cl_eq (cl_dn (c->d), "__builtin_constant_p")) return !cl_bcp (a);
  }
  return 0;
}
static int cl_inl_shape (struct cs_st *s)
{
  long i = 0;
  if (!s) return 1;
  if (s->k == S_BLOCK) { while (i < s->nk) { if (!cl_inl_shape (s->kid[i])) return 0; i++; } return 1; }
  if (s->k == S_IF && cl_inl_false (s->e)) return cl_inl_shape (s->b);
  if (s->k == S_IF) return cl_inl_ex_ok (s->e) && cl_inl_shape (s->a) && cl_inl_shape (s->b);
  if (s->k == S_DECL) {
    struct cs_dl *x = s->dl;
    while (x) {
      if (x->kind != 0 || !x->d || x->d->k != DK_VAR || x->d->sc == SC_STATIC || x->d->sc == SC_EXTERN || !cl_inl_ex_ok (x->d->init)) return 0;
      x = x->nxt;
    }
    return 1;
  }
  if (s->k == S_EXPR || s->k == S_RETURN) return cl_inl_ex_ok (s->e);
  return s->k == S_NULL;
}
static int cl_inl_returns (struct cs_st *s)
{
  long i = 0;
  if (!s) return 0;
  if (s->k == S_RETURN) return 1;
  if (s->k == S_IF && cl_inl_false (s->e)) return cl_inl_returns (s->b);
  if (s->k == S_IF) return cl_inl_returns (s->a) || cl_inl_returns (s->b);
  if (s->k == S_BLOCK) while (i < s->nk) { if (cl_inl_returns (s->kid[i])) return 1; i++; }
  return 0;
}
/* (the statements of S, a block's or itself, then those of V from I on) */
static struct cs_st **cl_inl_then (struct cs_st *s, struct cs_st **v, long i, long n, long *m)
{
  long k = 0, j = 0, ns = !s ? 0 : s->k == S_BLOCK ? s->nk : 1;
  struct cs_st **r = alloc ((ns + n - i + 1) * sizeof (struct cs_st *));
  while (j < ns) { r[k++] = s->k == S_BLOCK ? s->kid[j] : s; j++; }
  while (i < n) r[k++] = v[i++];
  *m = k;
  return r;
}
static struct cs_ex *cl_inl_val (struct cs_st **v, long n, struct cs_ty *rt)
{
  struct cs_st *b = 0;
  struct cs_ex *x = 0;
  long i = 0;
  while (i < n) {
    struct cs_st *s = v[i];
    if (s->k == S_NULL) { i++; continue; }
    if (s->k == S_BLOCK) { long m; struct cs_st **w = cl_inl_then (s, v, i + 1, n, &m); v = w; n = m; i = 0; continue; }
    if (s->k == S_RETURN) { x = s->e; break; }
    if (s->k == S_IF && cl_inl_false (s->e)) { long m; struct cs_st **w = cl_inl_then (s->b, v, i + 1, n, &m); v = w; n = m; i = 0; continue; }
    if (s->k == S_IF && cl_inl_returns (s)) {
      long ma, mb;
      struct cs_st **va = cl_inl_then (s->a, v, i + 1, n, &ma), **vb = cl_inl_then (s->b, v, i + 1, n, &mb);
      struct cs_ex *a = cl_inl_val (va, ma, rt), *c;
      if (!a) return 0;
      c = cl_inl_val (vb, mb, rt);
      if (!c) return 0;
      x = cs_mk (E_COND, rt, 0);
      cs_add (x, s->e); cs_add (x, a); cs_add (x, c);
      break;
    }
    if (!b) { b = alloc (sizeof (struct cs_st)); b->k = S_BLOCK; b->off = s->off; b->src = s->src; }
    cs_st_add (b, s);
    i++;
  }
  if (!x) return 0;
  if (b) {
    struct cs_st *l = alloc (sizeof (struct cs_st));
    struct cs_ex *sx = cs_mk (E_STMTX, rt, 0);
    l->k = S_EXPR; l->off = v[i]->off; l->src = v[i]->src; l->e = x;
    cs_st_add (b, l);
    sx->st = b;
    x = sx;
  }
  return x;
}
static struct cs_ex *cl_inl_body (struct cs_decl *d)
{
  struct cs_st *b = d->body;
  struct cs_ty *ft = cs_canon (d->t);
  if (!b || b->k != S_BLOCK || ft->k != TY_FUNC || !ft->to || cs_canon (ft->to)->k == TY_VOID) return 0;
  if (!cl_inl_shape (b)) return 0;
  return cl_inl_val (b->kid, b->nk, ft->to);
}
/* (does an argument name a local of the wrapper's body B: it goes to a temporary, so that the body's own local of
   that name does not hide it) */
static int cl_inl_names (struct cs_st *s, struct cs_decl *d)
{
  long i = 0;
  if (!s) return 0;
  if (s->k == S_DECL) { struct cs_dl *x = s->dl; while (x) { if (x->d && cl_eq (cl_dn (x->d), cl_dn (d))) return 1; x = x->nxt; } return 0; }
  if (s->k == S_IF) return cl_inl_names (s->a, d) || cl_inl_names (s->b, d);
  if (s->k == S_BLOCK) while (i < s->nk) { if (cl_inl_names (s->kid[i], d)) return 1; i++; }
  return 0;
}
static int cl_inl_hides (struct cs_st *b, struct cs_ex *e)
{
  long i = 0;
  if (e->k == E_REF && e->d && cl_inl_names (b, e->d)) return 1;
  while (i < e->nk) { if (cl_inl_hides (b, e->kid[i])) return 1; i++; }
  return 0;
}
/* the object an lvalue is, in a variable of the function or a global: the variable, its byte offset there and the
   size of the innermost subobject from there (a member's, an array's rest); 0 where csema cannot tell */
static int cl_objlv (struct cs_ex *x, struct cs_decl **var, long long *off, long long *sub)
{
  while (x->k == E_PAREN) x = cl_k (x, 0);
  if (x->k == E_REF && x->d && x->d->k == DK_VAR) {
    struct cs_ty *c = cs_canon (x->d->t);
    long long z;
    if (c->k == TY_ARRAY && c->n < 0) return 0;
    z = cs_ty_size (c);
    if (z <= 0) return 0;
    *var = x->d; *off = 0; *sub = z;
    return 1;
  }
  if (x->k == E_MEM && !x->arrow && x->fd && x->fd->width < 0) {
    struct cs_ty *c = cs_canon (x->t);
    long long z;
    if (!cl_objlv (cl_k (x, 0), var, off, sub)) return 0;
    if (c->k == TY_ARRAY && c->n < 0) return 0;
    z = cs_ty_size (c);
    *off = *off + x->fd->off / 8;
    *sub = z;
    return 1;
  }
  if (x->k == E_IDX) {
    struct cs_ex *b = cl_strip (cl_k (x, 0));
    long long ix, z = cs_ty_size (cs_canon (x->t));
    if (z <= 0 || !cl_int_const (cl_k (x, 1), &ix)) return 0;
    if (b->k == E_ICE && b->op == CK_ARRAYTOPOINTERDECAY) b = cl_strip (cl_k (b, 0));
    if (cs_canon (b->t)->k != TY_ARRAY || !cl_objlv (b, var, off, sub)) return 0;
    if (ix < 0 || ix * z > *sub) return 0;
    *off = *off + ix * z;
    *sub = *sub - ix * z;
    return 1;
  }
  return 0;
}
/* the size of the object a pointer expression points into, from where it points, where csema sees it (gcc's
   __builtin_object_size of type TY): the variable's rest for types 0 and 2, the innermost subobject's (a member's
   array) for 1 and 3; through an array's decay, & of an lvalue, and + or - a constant (debug's tst-fortify: buf + 9,
   a.buf1 + (O + 6)); -1 if not */
static long long cl_objsize (struct cs_ex *e, long long ty)
{
  struct cs_decl *var = 0;
  long long off = 0, sub = 0, adj = 0, whole;
  for (;;) {
    /* (a parameter of an inlined wrapper: its argument's, whether or not a temporary holds its value) */
    { struct cs_ex *a = cl_inl_arg (cl_strip (e)); if (a) { struct cl_inl *up = cl_inl_now; long long z; cl_inl_now = up->up; z = cl_objsize (a, ty); cl_inl_now = up; if (z < 0) return -1; z = z - adj; return z < 0 ? 0 : z; } }
    while (e->k == E_PAREN || ((e->k == E_ICE || e->k == E_CAST) && (e->op == CK_NOOP || e->op == CK_BITCAST))) e = cl_k (e, 0);
    if (e->k == E_BIN && e->nk == 2 && (cl_name_is (e, "+") || cl_name_is (e, "-"))) {
      struct cs_ty *pt = cs_canon (cl_k (e, 0)->t);
      long long c, z;
      if (pt->k != TY_PTR || !cl_int_const (cl_k (e, 1), &c)) return -1;
      z = cs_ty_size (cs_canon (pt->to));
      if (z <= 0) return -1;
      adj = adj + (cl_name_is (e, "+") ? c : -c) * z;
      e = cl_k (e, 0);
      continue;
    }
    if (e->k == E_ICE && e->op == CK_ARRAYTOPOINTERDECAY) { if (!cl_objlv (cl_strip (cl_k (e, 0)), &var, &off, &sub)) return -1; break; }
    if (e->k == E_UN && cl_name_is (e, "&")) { if (!cl_objlv (cl_strip (cl_k (e, 0)), &var, &off, &sub)) return -1; break; }
    return -1;
  }
  {
    struct cs_ty *c = cs_canon (var->t);
    whole = cs_ty_size (c);
  }
  if (adj < 0) return -1;
  if (ty & 1) { sub = sub - adj; return sub < 0 ? 0 : sub; }
  whole = whole - off - adj;
  return whole < 0 ? 0 : whole;
}
/* (a function's type, or a pointer to one) */
static int cl_fn_or_fnptr (struct cs_ty *t)
{
  struct cs_ty *c;
  if (!t) return 1;
  c = cs_canon (t);
  if (c->k == TY_FUNC) return 1;
  return c->k == TY_PTR && c->to && cs_canon (c->to)->k == TY_FUNC;
}
/* (C++, M2 Q18: a member named alone in a method, of this object or of its base subobjects, written without them) */
static int cl_bare_through (struct cs_ex *x)
{
  for (;;) {
    if (x->bare) return 1;
    if (!x->nk) return 0;
    x = cl_strip (cl_k (x, 0));
    if (!(x->k == E_MEM && !x->nlen && x->fd && x->fd->isbase)) return 0;
  }
}
static void cl_call (struct cs_ex *n, struct cl_list *o)
{
  struct cs_ex *callee = cl_k (n, 0), *c = cl_strip (callee);
  long na = n->nk - 1;
  char *name;
  /* ((*f) (...) calls what f points at; a _Generic's call is of the association it selected) */
  /* (only where f is a function's pointer or a function: (*addfnptr) (...) of a pointer to a function's pointer,
     gnulib's exclude.c call_addfn, loads the pointer first: du --exclude-from was a SIGSEGV) */
  for (;;) {
    while (c->k == E_PAREN || (c->k == E_UN && cl_name_is (c, "*") && cl_fn_or_fnptr (cl_k (c, 0)->t))) c = cl_strip (cl_k (c, 0));
    if (c->k != E_GENERIC) break;
    c = cl_strip (cl_k (c, c->val + 1));
  }
  if (c->k == E_MEM || c->k == E_IDX) {
    struct cl_list *p = cl_ex (c);
    int barem = c->k == E_MEM && cl_bare_through (c) && c->d && c->d->cls;
    if (p->n != 1 || (!p->v[0]->count && !barem)) cl_fail ("a call through a path that is not one node", 0);
    /* (C++: a method of this object named alone: its arguments its children, without them the leaf, as a
       function without parameters) */
    /* (C++, M2 Q18: the base's constructor or destructor called on this object's base subobject, in a constructor or
       the destructor: its name, its arguments or . (Shape / i, ~Shape / .), through the words pass's base call (the
       name of a class with children would read as C's literal there)) */
    if (barem && !c->bare && (c->d->mkind == 2 || c->d->mkind == 3)) {
      struct cl_list *x = cl_l ();
      cl_push (x, p->v[0]);
      if (na) cl_add_all (p->v[0], cl_args (n, 1)); else nd_add (p->v[0], cl_n ("."));
      cl_push (o, cl_nl ("base call", x));
      return;
    }
    if (barem) { if (na) cl_add_all (p->v[0], cl_args (n, 1)); cl_append (o, p); return; }
    if (na) cl_add_all (p->v[0], cl_args (n, 1));
    /* (C++: a method's call keeps Q1's path shape, make / 4 / . / get / .) */
    else if (c->k == E_MEM && c->d && c->d->cls) nd_add (p->v[0], cl_n ("."));
    else {
      /* (without arguments, a path from a value, : / x / . / f, the field read in a : of its own and then called,
         : / (: / x / . / f) / .: its own . after the path's, OpenSSL's (&s->ssl)->method->get_timeout (), ttpc "a leaf of
         C names no value: ."; as callmem's) */
      struct node *h = cl_cutok (p->v[0]);
      if (h != p->v[0]) { p = cl_l (); cl_push (p, h); }
      nd_add (h, cl_n ("."));
    }
    cl_append (o, p);
    return;
  }
  if (c->k == E_CAST || c->k == E_COND || c->k == E_CALL || c->k == E_BIN || c->k == E_UN) {
    struct cl_list *p = cl_ex (c);
    struct node *h = cl_cutok (cl_one (p));
    nd_add (h, cl_n ("."));
    cl_add_all (h, cl_args (n, 1));
    cl_push (o, h);
    return;
  }
  if (c->k != E_REF) cl_fail ("a call through what is no name", 0);
  if (c->d && c->d->errfn) { struct cl_list *v = cl_l (); cl_push (v, cl_n ("0")); cl_push (o, cl_cast_w ("void", v)); return; }
  name = cl_dn (c->d);
  /* a function of the tree the unit declares itself, with another count of
     parameters than the tree's definition (tst-bz20544's __cxa_at_quick_exit
     of 3, glibc's of 2): C calls what the unit declared, and gcc passes them
     all, so through a pointer of the unit's type, which ttpc counts nothing of */
  if (cl_own_proto_differs (c->d, name, na)) {
    struct cs_ex *to = cs_mk (E_CAST, callee->t, 0);
    struct cl_list *p;
    struct node *h;
    to->op = CK_BITCAST;
    cs_add (to, callee);
    p = cl_ex (to);
    h = cl_cutok (cl_one (p));
    nd_add (h, cl_n ("."));
    cl_add_all (h, cl_args (n, 1));
    cl_push (o, h);
    return;
  }
  /* (__builtin_assume_aligned (p, align [, misalign]): p, as a void * (liblzma's aligned_read32ne) */
  if (cl_eq (name, "__builtin_assume_aligned")) {
    struct cl_list *v = cl_l ();
    cl_itemx (cl_k (n, 1), v);
    cl_push (o, cl_cast_node (cl_ct (n->t), v));
    return;
  }
  /* (__builtin_prefetch (p [, rw [, locality]]): a hint, nothing done; p's effects kept, as a (void) p (OpenSSL's hashtable.c
     ossl_ht_get; rw and locality are constants) */
  if (cl_eq (name, "__builtin_prefetch") && na >= 1) {
    struct cl_list *v = cl_l ();
    cl_itemx (cl_k (n, 1), v);
    cl_push (o, cl_cast_w ("void", v));
    return;
  }
  if (cl_eq (name, "__builtin_expect")) {
    struct cl_list *v = cl_l ();
    cl_itemx (cl_k (n, 1), v);
    cl_push (o, cl_cast_node (cl_ct (n->t), v));
    return;
  }
  if (cl_eq (name, "__builtin_tgmath")) { cl_expr (cl_tgmath (n), o); return; }
  { char *lit = cl_nan_lit (n, name); if (lit) { cl_push (o, cl_n (lit)); return; } }
  if (C->in_global) { char *lit = cl_special_float (n, n); if (lit) { cl_push (o, cl_n (lit)); return; } }
  if (cl_eq (name, "__builtin_constant_p")) {
    cl_push (o, cl_n (cs_pick (cl_bcp (cl_k (n, 1)), "1", "0")));
    return;
  }
  /* (C++: __builtin_is_constant_evaluated, libstdc++'s std::__is_constant_evaluated and std::is_constant_evaluated: 0 in
     a function's code, which runs when the program does (the path libstdc++ takes for it: its other one is for a constant
     evaluation); a global's initializer, which g++ evaluates as a constant where it can, where it is 1, stops (not
     csema's cs_eval either: a condition folded to 1 would take the other path when the program runs)) */
  if (cl_eq (name, "__builtin_is_constant_evaluated")) {
    if (C->in_global) cl_fail ("__builtin_is_constant_evaluated in a global's initializer (g++ evaluates it as a constant, 1)", 0);
    cl_push (o, cl_n ("0"));
    return;
  }
  if (cl_eq (name, "__builtin_mempcpy")) {
    char *mc = cl_own ("memcpy");
    struct cl_list *t = cl_l (), *v = cl_l (), *w = cl_l ();
    if (na != 3) cl_fail ("__builtin_mempcpy without 3 arguments", 0);
    if (!cl_pure (cl_k (n, 3))) cl_fail ("__builtin_mempcpy of a count with effects", 0);
    cl_want (mc);
    cl_w (t, "address"); cl_w (t, "u8");
    cl_push (v, cl_nl (cl_ffname (mc), cl_args (n, 1)));
    cl_push (w, cl_cast_node (t, v));
    cl_push (w, cl_n ("+"));
    cl_push (w, cl_atom (cl_k (n, 3)));
    t = cl_l ();
    cl_w (t, "address"); cl_w (t, "void");
    v = cl_l ();
    cl_push (v, cl_nl (":", w));
    cl_push (o, cl_cast_node (t, v));
    return;
  }

  if (cl_starts (name, "__builtin_")) {
    char *b = name + 10;
    /* (and libstdc++'s std::abs's and glibc's C++ index and rindex: labs, llabs, index, rindex) */
    if (cl_starts (b, "mem") || cl_starts (b, "str") || cl_starts (b, "stp") || cl_eq (b, "free") || cl_eq (b, "malloc")
        || cl_eq (b, "labs") || cl_eq (b, "llabs") || cl_eq (b, "index") || cl_eq (b, "rindex")) name = b;
  }

  /* (C's fabs and copysign as gcc's builtins, but where the unit defines the function itself: its own, as gcc
     with -fno-builtin, which glibc's tests that define them have: test-tgmath and test-tgmath2 count the calls) */
  if (cl_eq (name, "copysign") || cl_eq (name, "copysignf") || cl_eq (name, "copysignl") || cl_eq (name, "fabs") || cl_eq (name, "fabsf") || cl_eq (name, "fabsl")) {
    struct cs_decl *dd = c->k == E_REF && c->d ? cs_lookup (c->d->name, c->d->nlen, 0) : 0;
    while (dd && !(dd->k == DK_FUNC && dd->hasbody)) dd = dd->prev;
    if (!dd || dd->builtin) name = cl_cat ("__builtin_", name);
  }
  /* (where long double is double, arm's EABI: the double's) */
  if (C->target == 3 && (cl_eq (name, "__builtin_copysignl") || cl_eq (name, "__builtin_fabsl") || cl_eq (name, "__builtin_signbitl") || cl_eq (name, "__builtin_huge_vall") || cl_eq (name, "__builtin_infl") || cl_eq (name, "__builtin_nanl") || cl_eq (name, "__builtin_nansl"))) name = cl_copy ((unsigned char *) name, cstrlen (name) - 1);
  if (cl_eq (name, "copysignf128") || cl_eq (name, "fabsf128")) name = cl_cat ("__builtin_", name);
  if (C->target != 1 && cl_ends (name, "f128") && (cl_eq (name, "__builtin_copysignf128") || cl_eq (name, "__builtin_fabsf128") || cl_eq (name, "__builtin_huge_valf128") || cl_eq (name, "__builtin_inff128") || cl_eq (name, "__builtin_nanf128") || cl_eq (name, "__builtin_nansf128") || cl_eq (name, "__builtin_signbitf128")))
    name = cl_cat (cl_copy ((unsigned char *) name, cstrlen (name) - 4), "l");
  /* (__builtin_complex (a, b), C's CMPLX: its complex type's value, a and b its parts (the user's form, 2026-11-18)) */
  if (cl_eq (name, "__builtin_complex") && na == 2) {
    struct cl_list *x = cl_l ();
    cl_append (x, cl_ct (n->t));
    cl_itemx (cl_k (n, 1), x);
    cl_itemx (cl_k (n, 2), x);
    cl_push (o, cl_nl (":", x));
    return;
  }
  /* (__builtin_inf is __builtin_huge_val, the same infinity: the libm tests' outside a constant) */
  if (cl_eq (name, "__builtin_inf")) name = "__builtin_huge_val";
  else if (cl_eq (name, "__builtin_infl")) name = "__builtin_huge_vall";
  /* (gcc's object-size checked builtins, a program's own call of one, tst-gnuglob's __builtin___strcpy_chk (d, s, 255):
     glibc's __strcpy_chk ..., as gcc calls them; with the size unknown, (size_t) -1, they check nothing) */
  if (cl_starts (name, "__builtin___") && cl_ends (name, "_chk")) {
    static char *chk[] = { "memcpy", "mempcpy", "memmove", "memset", "strcpy", "stpcpy", "strcat", "strncpy", "stpncpy", "strncat",
      "sprintf", "snprintf", "vsprintf", "vsnprintf", 0 };
    long q = 0;
    while (chk[q]) {
      if (cl_eq (name, cl_cat3 ("__builtin___", chk[q], "_chk"))) { cl_push (o, cl_call_node (cl_cat3 ("__", chk[q], "_chk"), n)); return; }
      q++;
    }
  }
  if (cl_eq (name, "__builtin_alloca")) { cl_push (o, cl_call_node ("alloca", n)); return; }
  if (cl_eq (name, "__builtin_add_overflow") || cl_eq (name, "__builtin_sub_overflow") || cl_eq (name, "__builtin_mul_overflow")) {

    struct cl_list *a0 = cl_ct (cl_k (n, 1)->t), *a1 = cl_ct (cl_k (n, 2)->t), *a2 = cl_ct (cl_k (n, 3)->t);
    char *sig = "";
    if (a0->n == 1 && a1->n == 1 && a2->n == 2 && cl_is (a2->v[0], "address"))
      sig = cl_cat3 (cl_cat3 ((char *) a0->v[0]->text, " ", (char *) a1->v[0]->text), " ", (char *) a2->v[1]->text);
    /* (a long long and an int into a long, tst-mktime4's: on a target of 8-byte words the long's own, as i64 is long there) */
    if (C->target != 3 && cl_eq (name, "__builtin_add_overflow") && cl_eq (sig, "i64 int long")) sig = "long int long";
    if (!cl_ovf_ok (name, sig)) cl_fail (name, sig);
    cl_push (o, cl_call_node (cl_cat3 (name, " ", sig), n));
    return;
  }
  if (cl_eq (name, "__builtin_isnan") || cl_eq (name, "__builtin_isinf_sign") || cl_eq (name, "__builtin_isinf") || cl_eq (name, "__builtin_signbit") || cl_eq (name, "__builtin_isfinite") || cl_eq (name, "__builtin_isunordered") || cl_eq (name, "__builtin_isless") || cl_eq (name, "__builtin_islessequal") || cl_eq (name, "__builtin_isgreater") || cl_eq (name, "__builtin_isgreaterequal") || cl_eq (name, "__builtin_islessgreater") || cl_eq (name, "__builtin_isnormal") || cl_eq (name, "__builtin_fpclassify")) {
    char *t;
    if (cl_eq (name, "__builtin_fpclassify")) t = cl_tword_int (cl_k (n, n->nk - 1)); else t = cl_tword_int (cl_k (n, 1));
    if (!(cl_eq (t, "float") || cl_eq (t, "double") || cl_eq (t, "long double") || cl_eq (t, "float128") || cl_eq (t, "float16"))) cl_fail (name, t);
    if (C->target == 3 && cl_eq (t, "long double")) t = "double";
    cl_push (o, cl_call_node (cl_cat3 (name, " ", t), n));
    return;
  }
  if (cl_eq (name, "__builtin_va_start") || cl_eq (name, "__builtin_c23_va_start")) { struct cl_list *x = cl_l (); cl_itemx (cl_k (n, 1), x); cl_push (o, cl_nl ("va_start", x)); return; }
  if (cl_eq (name, "__builtin_va_end")) { struct cl_list *x = cl_l (); cl_itemx (cl_k (n, 1), x); cl_push (o, cl_nl ("va_end", x)); return; }
  if (cl_eq (name, "__builtin_va_copy")) { struct cl_list *x = cl_l (); cl_itemx (cl_k (n, 1), x); cl_itemx (cl_k (n, 2), x); cl_push (o, cl_nl ("va_copy", x)); return; }
  /* (gcc's __builtin_object_size and __builtin_dynamic_object_size, which the fortify wrappers pass on: the object's size
     where csema sees it, a variable (an array, or & of one) less a constant index; else (size_t) -1 for types 0 and 1,
     0 for 2 and 3, as gcc where it knows nothing) */
  if ((cl_eq (name, "__builtin_object_size") || cl_eq (name, "__builtin_dynamic_object_size")) && na == 2) {
    long long ty = 0, sz = -1;
    struct cl_list *t = cl_ct (n->t), *v = cl_l ();
    /* (its type a comparison at level 2 and up, glibc's __glibc_objsize: __builtin_object_size (p, 2 > 1)) */
    {
      struct cs_ex *k = cl_k (n, 2);
      long long a, b;
      while (k->k == E_PAREN || k->k == E_ICE || k->k == E_CAST) k = cl_k (k, 0);
      if (k->k == E_BIN && k->nk == 2 && cl_int_const (cl_k (k, 0), &a) && cl_int_const (cl_k (k, 1), &b) && (cl_name_is (k, ">") || cl_name_is (k, "<") || cl_name_is (k, ">=") || cl_name_is (k, "<=") || cl_name_is (k, "==") || cl_name_is (k, "!=")))
        ty = cl_name_is (k, ">") ? a > b : cl_name_is (k, "<") ? a < b : cl_name_is (k, ">=") ? a >= b : cl_name_is (k, "<=") ? a <= b : cl_name_is (k, "==") ? a == b : a != b;
      else (void) cl_int_const (cl_k (n, 2), &ty);
    }
    sz = cl_objsize (cl_k (n, 1), ty);
    if (sz < 0) sz = (ty & 2) ? 0 : -1;
    cl_push (v, cl_n (cl_num (sz)));
    cl_push (o, cl_cast_node (t, v));
    return;
  }
  if (cl_eq (name, "__builtin_va_arg_pack") && cl_inl_now) {
    struct cl_inl *up = cl_inl_now;
    long a = up->fd->np + 1;
    cl_inl_now = up->up;
    while (a < up->call->nk) { if (up->tmp[a]) cl_push (o, cl_n (up->tmp[a])); else cl_arg (cl_k (up->call, a), o); a++; }
    cl_inl_now = up;
    return;
  }
  if (cl_eq (name, "__builtin_va_arg_pack")) { cl_push (o, cl_n ("va_arg_pack")); return; }
  if (cl_eq (name, "__builtin_va_arg_pack_len")) { cl_push (o, cl_n ("va_arg_pack_len")); return; }
  if (cl_starts (name, "__builtin_stdc_")) {
    struct cs_ex *a = cl_k (n, 1);
    char *w;
    while (a->k == E_ICE && a->op == CK_INTEGRALCAST) a = cl_k (a, 0);
    w = cl_tword_int (a);
    /* (u128 where ttpc has it, stdbit128.ff.txt: riscv64, x86_64, aarch64) */
    if (!(cl_eq (w, "u8") || cl_eq (w, "u16") || cl_eq (w, "u32") || cl_eq (w, "u64") || (cl_eq (w, "u128") && C->target != 3))) cl_fail (name, w);
    cl_push (o, cl_call_node (cl_cat3 (name, " ", w), n));
    return;
  }
  if (cl_eq (name, "__builtin_add_overflow_p") && C->target == 3) { cl_push (o, cl_call_node (cl_cat (name, " u32"), n)); return; }
  if (cl_eq (name, "__builtin_arm_get_fpscr")) { cl_push (o, cl_n (name)); return; }
  if (cl_eq (name, "__builtin_copysignf16") || cl_eq (name, "__builtin_huge_valf16")) { cl_push (o, cl_call_node (name, n)); return; }
  if (cl_builtin_listed (name) || cl_eq (name, "__atomic_always_lock_free")) { cl_push (o, cl_call_node (name, n)); return; }
  if (C->target != 3 && (cl_eq (name, "__builtin_unwind_init") || cl_eq (name, "__builtin_dwarf_cfa") || cl_eq (name, "__builtin_dwarf_sp_column") || cl_eq (name, "__builtin_eh_return") || cl_eq (name, "__builtin_eh_return_data_regno") || cl_eq (name, "__builtin_frob_return_addr") || cl_eq (name, "__builtin_init_dwarf_reg_size_table"))) { cl_push (o, cl_call_node (name, n)); return; }
  /* (arm's EHABI unwinder: __gcc_personality_v0 names the landing pad's registers too) */
  if (C->target == 3 && (cl_eq (name, "__builtin_frob_return_addr") || cl_eq (name, "__builtin_eh_return_data_regno"))) { cl_push (o, cl_call_node (name, n)); return; }
  if (C->target == 2 && (cl_eq (name, "__builtin_aarch64_autia1716") || cl_eq (name, "__builtin_aarch64_autib1716") || cl_eq (name, "__builtin_aarch64_chkfeat") || cl_eq (name, "__builtin_aarch64_gcspr") || cl_eq (name, "__builtin_aarch64_gcspopm") || cl_eq (name, "__builtin___clear_cache"))) { cl_push (o, cl_call_node (name, n)); return; }
  if (C->target == 2 && (cl_eq (name, "__builtin_aarch64_get_fpcr") || cl_eq (name, "__builtin_aarch64_get_fpsr")) && !na) { cl_push (o, cl_n (name)); return; }
  if (C->target == 2 && (cl_eq (name, "__builtin_aarch64_set_fpcr") || cl_eq (name, "__builtin_aarch64_set_fpsr"))) { cl_push (o, cl_call_node (name, n)); return; }
  if (C->target == 2) {
    /* libm's of aarch64 (builtins-aarch64.ff.txt) */
    static char *w[] = { "floor", "ceil", "trunc", "round", "roundeven", "rint", "nearbyint", "fmax", "fmin", "lrint", "llrint", "lround", "llround", 0 };
    long i = 0;
    while (w[i]) {
      char *b = cl_cat ("__builtin_", w[i]);
      if (cl_eq (name, b) || cl_eq (name, cl_cat (b, "f"))) { cl_push (o, cl_call_node (name, n)); return; }
      i++;
    }
  }

  if (C->target == 1 && !na && cl_eq (name, "__builtin_ia32_rdsspq")) { cl_push (o, cl_n1 (name, cl_n ("0"))); return; }
  if (C->target == 1 && (cl_eq (name, "__builtin_ia32_rdsspq") || cl_eq (name, "__builtin_ia32_incsspq") || cl_eq (name, "__builtin___clear_cache") || cl_eq (name, "__builtin_fabsf128") || cl_eq (name, "__builtin_copysignf128") || cl_eq (name, "__builtin_signbitf128") || cl_eq (name, "__builtin_huge_valf128") || cl_eq (name, "__builtin_nanf128") || cl_eq (name, "__builtin_ia32_pmovmskb128") || cl_eq (name, "__builtin_ia32_pshufb128") || cl_eq (name, "__builtin_ia32_cvtpd2ps") || cl_eq (name, "__builtin_sqrtl"))) { cl_push (o, cl_call_node (name, n)); return; }
  if (C->target == 1 && !na && (cl_eq (name, "__builtin_ia32_rdtsc") || cl_eq (name, "__builtin_ia32_pause") || cl_eq (name, "__builtin_ia32_xbegin") || cl_eq (name, "__builtin_ia32_xend") || cl_eq (name, "__builtin_ia32_xtest"))) { cl_push (o, cl_n (name)); return; }
  if (C->target == 1 && na == 3 && (cl_eq (name, "_mm_cmpistri") || cl_eq (name, "_mm_cmpistrc") || cl_eq (name, "_mm_cmpistrz"))) {

    long long imm;
    char *which = cs_pick (cl_eq (name, "_mm_cmpistri"), "i", cs_pick (cl_eq (name, "_mm_cmpistrc"), "ic", "iz"));
    struct cs_buf b;
    struct cl_list *x = cl_l ();
    long d = 28;
    int any = 0;
    if (!cl_int_const (cl_k (n, 3), &imm)) cl_fail ("an immediate that is no constant of", name);
    cs_b_init (&b);
    cs_b_str (&b, "__builtin_ia32_pcmpistr");
    cs_b_str (&b, which);
    cs_b_str (&b, "128 0x");
    while (d >= 0) {
      int v = (imm >> d) & 15;
      if (v || any || d == 0) { cs_b_byte (&b, "0123456789abcdef"[v]); any = 1; }
      d = d - 4;
    }
    cl_arg (cl_k (n, 1), x);
    cl_arg (cl_k (n, 2), x);
    cl_push (o, cl_nl (cl_copy (b.p, b.n), x));
    return;
  }
  if (C->target == 1 && cl_eq (name, "__builtin_cpu_init") && !na) { cl_push (o, cl_n ("__cpu_indicator_init")); return; }
  if (C->target == 1 && cl_eq (name, "__builtin_cpu_supports") && na == 1) {
    int f = cl_cpu_feature (cl_k (n, 1));
    if (f < 0) cl_fail ("a feature it does not know in", name);
    cl_push (o, cl_n1 (name, cl_n (cl_num (f))));
    return;
  }
  if (C->target == 1 && cl_eq (name, "__builtin_ia32_pblendvb128")) { cl_push (o, cl_call_node (name, n)); return; }
  if (C->target == 1 && cl_simd_imm (name, n, na, o)) return;
  if (cl_starts (name, "__builtin_")) cl_fail ("the builtin", name);
  /* (after the builtins: fabs, copysign ... are gcc's) */
  if (cl_asm_value_callee (c->d, cl_dn (c->d))) {
    struct cs_ex *to = cs_mk (E_CAST, callee->t, 0);
    struct cl_list *p;
    struct node *h;
    to->op = CK_BITCAST;
    cs_add (to, callee);
    p = cl_ex (to);
    h = cl_cutok (cl_one (p));
    nd_add (h, cl_n ("."));
    cl_add_all (h, cl_args (n, 1));
    cl_push (o, h);
    return;
  }
  if (c->d->k == DK_FUNC && cl_get (&C->ainlown, cl_own (name))) {
    struct cs_decl *fd = cl_get (&C->fn, cl_own (name));
    struct cs_st *r = fd ? cl_only_return (fd) : 0;
    struct cs_ex *inlv = r ? r->e : fd ? cl_inl_body (fd) : 0;
    struct cl_inl *w = cl_inl_now;
    long a = 1;
    /* (a wrapper's call of its own name inside it, inlined: the external's; C++'s glibc strchr (const char *, int), whose
       __builtin_strchr is strchr) */
    while (w) { if (w->fd == fd) inlv = 0; w = w->up; }
    if (inlv) {
      struct cl_inl in;
      struct cl_list *v = cl_l ();
      in.fd = fd; in.call = n; in.up = cl_inl_now;
      in.tmp = alloc ((n->nk + 1) * sizeof (char *));
      while (a < n->nk) {
        in.tmp[a] = 0;
        if (!cl_pure (cl_k (n, a)) || (!r && cl_inl_hides (fd->body, cl_k (n, a)))) {
          struct cl_list *x = cl_l ();
          cl_ia_count = cl_ia_count + 1;
          in.tmp[a] = cl_cat ("__ia_", cl_num (cl_ia_count));
          cl_append (x, cl_ct (cl_k (n, a)->t));
          {
            /* (under char * pointer or u8 * pointer an item that starts with a leaf, * pointer or & address
               in a :, as cl_decl writes a local's: ttpc reads a leaf item there as text, and coreutils'
               error () printed "getprogname: ", fprintf (stderr, "%s: ", getprogname ()) through fortify's
               inline fprintf; *pp++ likewise) */
            struct cl_list *it = cl_l ();
            char *tj = cl_join (cl_ct (cl_k (n, a)->t));
            cl_itemx (cl_k (n, a), it);
            cl_vec_one (cl_k (n, a)->t, it);
            if (cl_textj (tj) && it->n
                && (!it->v[0]->count || cl_is (it->v[0], "content") || cl_is (it->v[0], "address"))) cl_push (x, cl_nl (":", it));
            else cl_append (x, it);
          }
          cl_push (v, cl_nl (cl_cat (in.tmp[a], ":"), x));
        }
        a++;
      }
      cl_inl_now = &in;
      cl_itemx (inlv, v);
      cl_inl_now = in.up;
      cl_push (o, cl_nl (":", v));
      return;
    }
  }
  if (c->d->k == DK_FUNC) { name = cl_own (name); cl_want (name); }
  /* (a call through a global pointer, with arguments: its own name, wanted, as its value's E_REF; string's
     tester calls memset through static __typeof (memset) *volatile memset_indirect, which was left out) */
  else if (na && c->d->k == DK_VAR && !c->d->local && !c->d->global && !cl_has (&C->regvar, name)) { name = cl_own (name); cl_want (name); }
  else if (!na) {
    struct cl_list *v = cl_ex (c);
    nd_add (v->v[0], cl_n ("."));
    cl_append (o, v);
    return;
  }
  {
    char *sn = 0;
    if (c->d->k == DK_VAR && c->d->global) sn = c->d->global;
    /* (a parameter's or a local's name as cl_lname writes it: tsearch's trecurse calls its parameter action,
       which another unit has as a type's name: the call was of action, the parameter action') */
    if (!sn && c->bare && c->d->cls && c->d->mstatic) sn = cl_vmeth (c->d);
    if (!sn) sn = c->d->k == DK_PARAM || (c->d->k == DK_VAR && c->d->local) ? cl_dlname (c->d, name) : cl_ffname (name);
    if (c->d->k == DK_FUNC && cl_wref (cl_dn (c->d))) cl_push (o, cl_n1 ("weak", cl_call_node (sn, n)));
    else {
      struct node *rc = c->d->k == DK_FUNC ? cl_rc_call (sn, name, n) : 0;
      cl_push (o, rc ? rc : cl_call_node (sn, n));
    }
  }
}

static void cl_offsetof (struct cs_ex *e, struct cl_list *o)
{
  struct node *n = e->src;
  struct node *a = cl_n ("address"), *b = cl_n ("address");
  struct cl_list *t = cl_ct (e->lhsty);
  long i = 1;
  cl_add_all (b, t);
  nd_add (b, cl_n ("0"));
  nd_add (b, cl_n ("."));
  while (i < n->count) {
    struct node *k = n->kids[i];
    if (cs_is (k, "[]")) {
      struct node *x = k->kids[0];
      if (x->count || !cl_digit (x->text[0])) cl_fail ("an offsetof of an index that is no number", 0);
      nd_add (b, cl_n (nd_cstr (x)));
    } else {
      struct node *nm = cs_is (k, ".") ? k->kids[0] : k;
      nd_add (b, cl_n (cl_ffname (nd_cstr (nm))));
    }
    i++;
  }
  nd_add (a, b);
  {
    struct cl_list *c = cl_l ();
    cl_w (c, cs_pick (C->target == 3, "u32", "u64"));
    cl_push (c, a);
    cl_push (o, cl_nl ("cast:", c));
  }
}
/* foldf and f16bits: a floating constant as a double (literals, parentheses, casts, + and -), then its bits as binary16 or bfloat16, rounded to nearest, ties to even */
static int cl_foldf (struct cs_ex *n, struct cl_big **nn, struct cl_big **dd, int *neg)
{
  int k = n->k;
  if (k == E_FLT) { cl_lit_ratio (cl_lit_text (n), nn, dd); return 1; }
  if (k == E_INT) { *nn = cl_big_small ((unsigned long long) n->val); *dd = cl_big_small (1); return 1; }
  if (k == E_PAREN || k == E_ICE || k == E_CAST || k == E_CONST) return cl_foldf (cl_k (n, 0), nn, dd, neg);
  if (k == E_UN && (cl_name_is (n, "-") || cl_name_is (n, "+"))) {
    if (!cl_foldf (cl_k (n, 0), nn, dd, neg)) return 0;
    if (cl_name_is (n, "-")) *neg = !*neg;
    return 1;
  }
  return 0;
}
/* a fixed point literal: its value as clang writes it (a fixed point literal's, an integer
   literal's), C's suffix of the type t (c2ff's fixedlit) */
static char *cl_fix_lit (struct cs_ex *v, struct cs_ty *t, int neg)
{
  struct cs_buf b;
  int c = cs_fix_code (t);
  cs_b_init (&b);
  if (neg) cs_b_byte (&b, '-');
  if (v->k == E_FIX) cs_fix_text (&b, (unsigned long long) v->val, cs_fix_scale (v->t));
  else cs_b_ull (&b, (unsigned long long) v->val);
  if (cs_fix_uns (t)) cs_b_byte (&b, 'u');
  if (c % 3 == 0) cs_b_byte (&b, 'h');
  if (c % 3 == 2) cs_b_byte (&b, 'l');
  if (c % 6 < 3) cs_b_byte (&b, 'r'); else cs_b_byte (&b, 'k');
  cs_b_byte (&b, 0);
  return (char *) b.p;
}
static char *cl_f16_bits (struct cs_ex *n)
{
  struct cl_big *nn, *dd, *q;
  int neg = 0, isf16 = cs_kind (n->t) != TY_BF16;
  long long e2, e, be, shift, bias, eb, fb;
  unsigned long long m = 0, r = 0, qq, rest, half;
  long i;
  if (!cl_foldf (n, &nn, &dd, &neg)) cl_fail ("a float16's initializer that is no constant here", 0);
  eb = 8; fb = 7; bias = 127;
  if (isf16) { eb = 5; fb = 10; bias = 15; }
  if (!cl_big_zero (nn)) {
    q = cl_ratq (nn, dd, 53, 0 - 1074, &e2);
    i = q->n - 1;
    while (i >= 0) { m = (m << 32) | q->w[i]; i--; }
    /* (a double's value m * 2^e2; subnormal doubles are far below binary16's and bfloat16's) */
    e = e2 + cl_big_bits (q) - 1;
    while (m < (1ULL << 52)) { m = m << 1; e2 = e2 - 1; }
    e = e2 + 52;
    shift = 52 - fb;
    be = e + bias;
    if (be <= 0) { shift = shift + 1 - be; be = 0; }
    if (shift > 62) shift = 62;
    qq = m >> shift;
    rest = m & ((1ULL << shift) - 1);
    half = 1ULL << (shift - 1);
    if (rest > half || (rest == half && (qq & 1))) qq++;
    if (be) r = ((unsigned long long) (be - 1) << fb) + qq; else r = qq;
    if (r >= (((1ULL << eb) - 1) << fb)) r = ((1ULL << eb) - 1) << fb;
  }
  if (neg) r = r | (1ULL << (eb + fb));
  {
    static char *dg = "0123456789abcdef";
    char buf[24];
    long p = 22;
    buf[23] = 0;
    if (r == 0) { buf[p] = '0'; p--; }
    while (r) { buf[p] = dg[r & 15]; r = r >> 4; p--; }
    buf[p] = 'x'; p--;
    buf[p] = '0';
    return cl_copy ((unsigned char *) buf + p, 23 - p);
  }
}
/* fold128: a constant of 128-bit integers, its value modulo 2^128 in 32-bit
   words, neg if it is negative (wrapped by its type where a cast or an operator
   has one) */
struct cl_v128 { unsigned int w[4]; int neg; };
static struct cl_v128 *cl_128_new (void) { struct cl_v128 *r = alloc (sizeof (struct cl_v128)); r->w[0] = 0; r->w[1] = 0; r->w[2] = 0; r->w[3] = 0; r->neg = 0; return r; }
/* wrapped by the type: its width and sign, as tword says; 0 for no integer type */
static struct cl_v128 *cl_128_wrap (struct cl_v128 *v, struct cs_ty *ty)
{
  char *t = cl_join (cl_ct (ty));
  long bits = 0, i = 0;
  int sg = 0;
  struct cl_v128 *r = cl_128_new ();
  if (cl_eq (t, "i128")) { bits = 128; sg = 1; }
  else if (cl_eq (t, "u128")) bits = 128;
  else if (cl_eq (t, "long") || cl_eq (t, "i64")) { bits = 64; sg = 1; }
  else if (cl_eq (t, "u64")) bits = 64;
  else if (cl_eq (t, "int") || cl_eq (t, "i32")) { bits = 32; sg = 1; }
  else if (cl_eq (t, "u32")) bits = 32;
  else if (cl_eq (t, "short") || cl_eq (t, "i16")) { bits = 16; sg = 1; }
  else if (cl_eq (t, "u16")) bits = 16;
  else if (cl_eq (t, "char")) { bits = 8; if (C->target == 1) sg = 1; }
  else if (cl_eq (t, "i8")) { bits = 8; sg = 1; }
  else if (cl_eq (t, "u8")) bits = 8;
  else return 0;
  while (i < 4) {
    long lo = i * 32;
    if (bits >= lo + 32) r->w[i] = v->w[i];
    else if (bits > lo) r->w[i] = v->w[i] & ((1U << (bits - lo)) - 1U);
    i++;
  }
  i = (bits - 1) / 32;
  if (sg && ((r->w[i] >> ((bits - 1) % 32)) & 1U)) {
    long j = i;
    r->neg = 1;
    if (bits % 32) r->w[i] = r->w[i] | ~((1U << (bits % 32)) - 1U);
    j = i + 1;
    while (j < 4) { r->w[j] = 0xffffffffU; j++; }
  }
  return r;
}
static struct cl_v128 *cl_128_add (struct cl_v128 *a, struct cl_v128 *b, int minus)
{
  struct cl_v128 *r = cl_128_new ();
  unsigned long long c = minus;
  long i = 0;
  while (i < 4) {
    unsigned int y = b->w[i];
    if (minus) y = ~y;
    c = c + a->w[i] + y;
    r->w[i] = (unsigned int) c;
    c = c >> 32;
    i++;
  }
  return r;
}
static struct cl_v128 *cl_128_mul (struct cl_v128 *a, struct cl_v128 *b)
{
  struct cl_v128 *r = cl_128_new ();
  long i = 0;
  while (i < 4) {
    unsigned long long c = 0;
    long j = 0;
    while (i + j < 4) {
      c = c + (unsigned long long) a->w[i] * b->w[j] + r->w[i + j];
      r->w[i + j] = (unsigned int) c;
      c = c >> 32;
      j++;
    }
    i++;
  }
  return r;
}
/* << (right 0) or >> (right 1) of a's value, by s bits */
static struct cl_v128 *cl_128_shift (struct cl_v128 *a, long long s, int right)
{
  struct cl_v128 *r = cl_128_new ();
  unsigned int fill = 0;
  long i = 0;
  if (right && a->neg) fill = 0xffffffffU;
  if (s < 0) s = 0;
  if (s >= 128) { if (right) { i = 0; while (i < 4) { r->w[i] = fill; i++; } } return r; }
  while (i < 4) {
    long from = i * 32;
    long ws, bs;
    unsigned int low, high;
    if (right) from = from + s; else from = from - s;
    if (from >= 0) ws = from / 32; else ws = 0 - ((31 - from) / 32);
    bs = from - ws * 32;
    if (ws < 0) low = 0; else if (ws > 3) low = fill; else low = a->w[ws];
    if (ws + 1 < 0) high = 0; else if (ws + 1 > 3) high = fill; else high = a->w[ws + 1];
    if (bs) r->w[i] = (low >> bs) | (high << (32 - bs)); else r->w[i] = low;
    i++;
  }
  return r;
}
static struct cl_v128 *cl_fold128 (struct cs_ex *n)
{
  int k = n->k;
  long i = 0;
  if (k == E_INT) {
    struct cl_v128 *r = cl_128_new ();
    unsigned long long u = (unsigned long long) n->val;
    r->w[0] = (unsigned int) u;
    r->w[1] = (unsigned int) (u >> 32);
    return r;
  }
  if (k == E_CONST) {
    long long cv;
    if (cl_const_val (n, &cv)) {
      struct cl_v128 *r = cl_128_new ();
      unsigned long long u = (unsigned long long) cv;
      r->w[0] = (unsigned int) u;
      r->w[1] = (unsigned int) (u >> 32);
      if (cv < 0) { r->w[2] = 0xffffffffU; r->w[3] = 0xffffffffU; r->neg = 1; }
      return r;
    }
  }
  if (k == E_PAREN || k == E_CONST) return cl_fold128 (cl_k (n, 0));
  if (k == E_ICE || k == E_CAST) {
    struct cl_v128 *v = cl_fold128 (cl_k (n, 0));
    if (!v) return 0;
    return cl_128_wrap (v, n->t);
  }
  if (k == E_UN) {
    struct cl_v128 *v, *z = cl_128_new ();
    if (cl_name_is (n, "post++") || cl_name_is (n, "post--")) return 0;
    v = cl_fold128 (cl_k (n, 0));
    if (!v) return 0;
    if (cl_name_is (n, "-")) return cl_128_wrap (cl_128_add (z, v, 1), n->t);
    if (cl_name_is (n, "~")) { while (i < 4) { z->w[i] = ~v->w[i]; i++; } return cl_128_wrap (z, n->t); }
    if (cl_name_is (n, "+")) return cl_128_wrap (v, n->t);
    return 0;
  }
  if (k == E_BIN) {
    struct cl_v128 *a = cl_fold128 (cl_k (n, 0)), *b = cl_fold128 (cl_k (n, 1)), *r = cl_128_new ();
    if (!a || !b) return 0;
    if (cl_name_is (n, "|")) { while (i < 4) { r->w[i] = a->w[i] | b->w[i]; i++; } }
    else if (cl_name_is (n, "&")) { while (i < 4) { r->w[i] = a->w[i] & b->w[i]; i++; } }
    else if (cl_name_is (n, "^")) { while (i < 4) { r->w[i] = a->w[i] ^ b->w[i]; i++; } }
    else if (cl_name_is (n, "+")) r = cl_128_add (a, b, 0);
    else if (cl_name_is (n, "-")) r = cl_128_add (a, b, 1);
    else if (cl_name_is (n, "*")) r = cl_128_mul (a, b);
    else if (cl_name_is (n, "<<") || cl_name_is (n, ">>")) {
      long long s = b->w[0];
      if (b->w[1] || b->w[2] || b->w[3]) s = 128;
      r = cl_128_shift (a, s, cl_name_is (n, ">>"));
    }
    else return 0;
    return cl_128_wrap (r, n->t);
  }
  return 0;
}
/* as a number node: the value below 2^64 in hex, else -N (N at most 2^63) */
static struct node *cl_128_node (struct cl_v128 *v)
{
  static char *dg = "0123456789abcdef";
  char buf[24];
  long p = 22;
  unsigned long long u;
  buf[23] = 0;
  if (v->w[2] == 0 && v->w[3] == 0) {
    u = ((unsigned long long) v->w[1] << 32) | v->w[0];
    if (u == 0) { buf[p] = '0'; p--; }
    while (u) { buf[p] = dg[u & 15]; u = u >> 4; p--; }
    buf[p] = 'x'; p--;
    buf[p] = '0';
    return cl_n (cl_copy ((unsigned char *) buf + p, 23 - p));
  }
  {
    struct cl_v128 *z = cl_128_new (), *m = cl_128_add (z, v, 1);
    if (m->w[2] || m->w[3] || m->w[1] > 0x80000000U || (m->w[1] == 0x80000000U && m->w[0])) cl_fail ("a 128-bit constant wider than 64 bits in a global, which ttpc has no form of", 0);
    u = ((unsigned long long) m->w[1] << 32) | m->w[0];
    while (u) { buf[p] = '0' + (char) (u % 10); u = u / 10; p--; }
    buf[p] = '-';
    return cl_n (cl_copy ((unsigned char *) buf + p, 23 - p));
  }
}
/* ---- C's complex arithmetic (the master's plan, 2026-11-18): ttpc has no operator of a complex value, so
   each is written of its parts, as gcc does it: + and - part by part, * and / libgcc's __mulXc3 and __divXc3
   (each type's, gcc's calls at -O0 and -O2), a real operand kept real (C's usual conversions made it complex:
   gcc keeps it, so 3.0 + z leaves z's imaginary part as it is), == and != both parts. In a function the
   operands go to temporaries first, each evaluated once: a : of them and the result (C's ({ ... })). */
static long cl_cx_count;
static int cl_cx_group (struct cs_ex *e);
static struct node *cl_g3 (struct node *a, char *op, struct node *b)
{
  struct cl_list *x = cl_l ();
  cl_push (x, a);
  cl_push (x, cl_n (op));
  cl_push (x, b);
  return cl_nl (":", x);
}
static struct node *cl_g2 (char *op, struct node *a)
{
  struct cl_list *x = cl_l ();
  cl_push (x, cl_n (op));
  cl_push (x, a);
  return cl_nl (":", x);
}
static int cl_cx_is (struct cs_ty *t);
static struct cs_ex *cl_cx_real_of (struct cs_ex *e)
{
  struct cs_ex *s = e;
  while (s->k == E_PAREN) s = cl_k (s, 0);
  /* (a real operand, as clang's AST keeps it: converted to the part type alone) */
  if (!cl_cx_is (s->t)) return s;
  if ((s->k == E_ICE || s->k == E_CAST) && (s->op == CK_FLOATINGREALTOCOMPLEX || s->op == CK_INTEGRALREALTOCOMPLEX)) return cl_k (s, 0);
  return 0;
}
static int cl_cx_is (struct cs_ty *t) { return cs_kind (t) == TY_COMPLEX; }
/* an operand in a temporary of the function, its name in *nm, its declaration onto d; a real one (*real) of
   the complex type's part type */
static void cl_cx_tmp (struct cs_ex *e, struct cs_ty *ct, struct cl_list *d, char **nm, int *real)
{
  struct cs_ex *r = cl_cx_real_of (e);
  struct cl_list *x = cl_l ();
  cl_cx_count = cl_cx_count + 1;
  *nm = cl_cat ("__cx_", cl_num (cl_cx_count));
  *real = r != 0;
  if (r) {
    struct cl_list *v = cl_l ();
    cl_append (x, cl_ct (cs_canon (ct)->to));
    cl_itemx (r, v);
    cl_push (x, cl_cast_node (cl_ct (cs_canon (ct)->to), v));
  } else if (cl_cx_group (e)) {
    /* (an operand itself written as a :, which after a declaration would be its items: assigned) */
    cl_append (x, cl_ct (e->t));
    cl_push (d, cl_nl (cl_cat (*nm, ":"), x));
    cl_push (d, cl_n (*nm));
    cl_push (d, cl_n ("="));
    cl_itemx (e, d);
    return;
  } else {
    if (!cl_cx_is (e->t)) cl_fail ("a complex operation's operand of no complex type", 0);
    cl_append (x, cl_ct (e->t));
    cl_itemx (e, x);
  }
  cl_push (d, cl_nl (cl_cat (*nm, ":"), x));
}
static struct node *cl_cx_part (char *nm, int real, int im)
{
  if (real) { if (im) return 0; return cl_n (nm); }
  return cl_n1 (cs_pick (im, "imag", "real"), cl_n (nm));
}
static struct node *cl_cx_zero (struct cs_ty *ct)
{
  struct cl_list *v = cl_l ();
  cl_push (v, cl_n ("0"));
  return cl_cast_node (cl_ct (cs_canon (ct)->to), v);
}
/* libgcc's function of a complex multiply or divide of the parts' type */
static char *cl_cx_fn (char *what, struct cs_ty *ct)
{
  int k = cs_kind (cs_canon (ct)->to);
  char *m = "dc3";
  if (k == TY_FLOAT) m = "sc3";
  else if (k == TY_LDOUBLE) { if (C->target == 1) m = "xc3"; else if (C->target == 3) m = "dc3"; else m = "tc3"; }
  else if (k == TY_FLOAT128) m = "tc3";
  else if (k != TY_DOUBLE) cl_fail ("a complex multiply or divide of that type", 0);
  return cl_cat3 ("__", what, m);
}
static void cl_cx_lit (struct cs_ty *ct, struct node *re, struct node *im, struct cl_list *g)
{
  cl_append (g, cl_ct (ct));
  cl_push (g, re);
  cl_push (g, im);
}
/* the value of l op r, op one of + - * / == !=, ct the complex type the operation is of */
static void cl_cx_bin (char *op, struct cs_ex *l, struct cs_ex *r, struct cs_ty *ct, struct cl_list *o)
{
  struct cl_list *g = cl_l ();
  char *a, *b;
  int ar, br;
  struct node *ra, *ia, *rb, *ib;
  if (C->in_global) cl_fail ("complex arithmetic in a global's value", op);
  cl_cx_tmp (l, ct, g, &a, &ar);
  cl_cx_tmp (r, ct, g, &b, &br);
  if (ar && br) cl_fail ("a complex operation of two real operands", op);
  ra = cl_cx_part (a, ar, 0); ia = cl_cx_part (a, ar, 1);
  rb = cl_cx_part (b, br, 0); ib = cl_cx_part (b, br, 1);
  if (cl_eq (op, "+") || cl_eq (op, "-")) {
    struct node *im;
    if (!ar && !br) im = cl_g3 (ia, op, ib);
    else if (br) im = ia;
    else if (cl_eq (op, "+")) im = ib;
    else im = cl_g2 ("-", ib);
    cl_cx_lit (ct, cl_g3 (ra, op, rb), im, g);
  } else if (cl_eq (op, "*") && (ar || br)) {
    if (br) cl_cx_lit (ct, cl_g3 (ra, "*", rb), cl_g3 (ia, "*", rb), g);
    else cl_cx_lit (ct, cl_g3 (ra, "*", rb), cl_g3 (ra, "*", ib), g);
  } else if (cl_eq (op, "/") && br) {
    cl_cx_lit (ct, cl_g3 (ra, "/", rb), cl_g3 (ia, "/", rb), g);
  } else if (cl_eq (op, "*") || cl_eq (op, "/")) {
    struct cl_list *args = cl_l ();
    cl_push (args, ra);
    if (ar) cl_push (args, cl_cx_zero (ct)); else cl_push (args, ia);
    cl_push (args, rb);
    cl_push (args, ib);
    cl_push (g, cl_nl (cl_cx_fn (cs_pick (cl_eq (op, "*"), "mul", "div"), ct), args));
  } else if (cl_eq (op, "==") || cl_eq (op, "!=")) {
    struct node *c1 = cl_g3 (ra, op, rb), *c2;
    if (!ia) ia = cl_cx_zero (ct);
    if (!ib) ib = cl_cx_zero (ct);
    c2 = cl_g3 (ia, op, ib);
    cl_push (g, cl_g3 (c1, cs_pick (cl_eq (op, "=="), "&&", "||"), c2));
  } else cl_fail ("the complex operator", op);
  cl_push (o, cl_nl (":", g));
}
/* a conversion to, from or between complex types (CK_FLOATINGREALTOCOMPLEX ...), else 0 */
static int cl_cx_conv (struct cs_ex *n, struct cl_list *o)
{
  int op = n->op;
  struct cs_ex *e = cl_k (n, 0);
  struct cl_list *g = cl_l ();
  char *a;
  int ar;
  if (!(n->k == E_ICE || n->k == E_CAST)) return 0;
  if (op == CK_FLOATINGREALTOCOMPLEX || op == CK_INTEGRALREALTOCOMPLEX) {
    struct cl_list *v = cl_l ();
    cl_itemx (e, v);
    cl_cx_lit (n->t, cl_cast_node (cl_ct (cs_canon (n->t)->to), v), cl_cx_zero (n->t), g);
    cl_push (o, cl_nl (":", g));
    return 1;
  }
  if (op == CK_FLOATINGCOMPLEXTOREAL) {
    /* (its real part: the operand once, no temporary) */
    struct cl_list *v = cl_l (), *x = cl_l ();
    cl_itemx (e, x);
    cl_push (v, cl_nl ("real", x));
    cl_push (o, cl_cast_node (cl_ct (n->t), v));
    return 1;
  }
  if (op == CK_FLOATINGCOMPLEXCAST || op == CK_FLOATINGCOMPLEXTOBOOLEAN) {
    struct cl_list *v1 = cl_l (), *v2 = cl_l ();
    if (C->in_global) cl_fail ("a complex conversion in a global's value", 0);
    cl_cx_tmp (e, e->t, g, &a, &ar);
    if (op == CK_FLOATINGCOMPLEXCAST) {
      cl_push (v1, cl_cx_part (a, 0, 0));
      cl_push (v2, cl_cx_part (a, 0, 1));
      cl_cx_lit (n->t, cl_cast_node (cl_ct (cs_canon (n->t)->to), v1), cl_cast_node (cl_ct (cs_canon (n->t)->to), v2), g);
    } else if (op == CK_FLOATINGCOMPLEXTOREAL) {
      cl_push (v1, cl_cx_part (a, 0, 0));
      cl_push (g, cl_cast_node (cl_ct (n->t), v1));
    } else {
      cl_push (g, cl_g3 (cl_g3 (cl_cx_part (a, 0, 0), "!=", cl_cx_zero (e->t)), "||", cl_g3 (cl_cx_part (a, 0, 1), "!=", cl_cx_zero (e->t))));
    }
    cl_push (o, cl_nl (":", g));
    return 1;
  }
  if (op == CK_INTEGRALCOMPLEXCAST || op == CK_INTEGRALCOMPLEXTOREAL || op == CK_INTEGRALCOMPLEXTOBOOLEAN || op == CK_FLOATINGCOMPLEXTOINTEGRALCOMPLEX || op == CK_INTEGRALCOMPLEXTOFLOATINGCOMPLEX)
    cl_fail ("a conversion of an integer complex type", 0);
  return 0;
}
/* a complex value tested for truth (a condition, !, && and ||'s operands, ?:'s condition, which clang's AST
   leaves as they are): either part nonzero, a : of its temporary and that test */
static void cl_cx_truth (struct cs_ex *e, struct cl_list *o)
{
  struct cl_list *g = cl_l ();
  char *a;
  int ar;
  if (C->in_global) cl_fail ("a complex value's truth in a global's value", 0);
  cl_cx_tmp (e, e->t, g, &a, &ar);
  cl_push (g, cl_g3 (cl_g3 (cl_cx_part (a, 0, 0), "!=", cl_cx_zero (e->t)), "||", cl_g3 (cl_cx_part (a, 0, 1), "!=", cl_cx_zero (e->t))));
  cl_push (o, cl_nl (":", g));
}
/* a value tested for truth: a complex one by its parts */
static void cl_testx (struct cs_ex *e, struct cl_list *o)
{
  struct cs_ex *s = e;
  while (s->k == E_PAREN) s = cl_k (s, 0);
  if (cl_cx_is (s->t)) cl_cx_truth (s, o); else cl_itemx (e, o);
}
/* C++ (Q11): a cast by name's word, static cast, const cast or reinterpret cast (n->ncast), in the old form name: holding
   the type run, as cast: (the words pass writes the name, then the type's words): in the place of the cast: C's cast
   writes (cl_expr0 wrote one node cast:), else around what it wrote, the value converted already (a conversion to bool
   written as a comparison); before a value that is no C conversion, a class value or a move's object (1b, 3b) */
static char *cl_ncast_w[] = { "cast:", "static cast:", "const cast:", "reinterpret cast:" };
static void cl_expr0 (struct cs_ex *n, struct cl_list *o);
static void cl_expr (struct cs_ex *n, struct cl_list *o)
{
  int c = n->ncast;
  struct cl_list *x, *t;
  if (!c) { cl_expr0 (n, o); return; }
  if (n->k != E_CAST) { cl_push (o, cl_nl (cl_ncast_w[c], cl_ct (n->ncty))); cl_expr0 (n, o); return; }
  n->ncast = 0;
  x = cl_ex (n);
  n->ncast = c;
  if (x->n == 1 && cl_is (x->v[0], "cast:") && x->v[0]->count) {
    struct node *h = x->v[0];
    long i = 0;
    t = cl_l ();
    while (i < h->count) { cl_push (t, h->kids[i]); i++; }
    cl_push (o, cl_nl (cl_ncast_w[c], t));
    return;
  }
  t = cl_ct (n->t);
  cl_append (t, x);
  cl_push (o, cl_nl (cl_ncast_w[c], t));
}
/* (F-37: an operator of one vector: ttpc has none (it stops on one), so csema writes the binary one, in a cast to the vector's type,
   as C's (VT) (0 - v): ~v as v ^ -1, -v of integers as 0 - v, of floats as its sign bits flipped, (VT) ((VU) v ^ the sign bit), as
   gcc does (0 - v and -0.0 - v are other values at 0 and at NaN); +v is v) */
static struct cs_ex *cl_vec_unary (struct cs_ex *n)
{
  struct cs_ex *x = cl_k (n, 0), *m, *b, *c;
  struct cs_ty *vt = cs_unqual (n->t), *et = cs_canon (cs_canon (n->t)->to);
  if (cl_name_is (n, "+")) return x;
  if (cl_name_is (n, "~") || cs_is_int (et)) {
    m = cs_mk (E_INT, cs_basic (TY_INT), 0);
    m->val = cl_name_is (n, "~") ? -1 : 0;
    m->isval = 1;
    b = cl_name_is (n, "~") ? cs_binary ("^", x, m) : cs_binary ("-", m, x);
  } else {
    long es = cs_ty_size (et);
    struct cs_ty *vu = cs_ty_new (TY_VECTOR);
    if (es != 4 && es != 8) cl_fail ("- of a vector whose floats are not 4 or 8 bytes", 0);
    vu->n = cs_canon (n->t)->n;
    vu->to = cs_basic (es == 8 ? TY_ULLONG : TY_UINT);
    c = cs_mk1 (E_CAST, vu, 0, x);
    c->op = CK_BITCAST;
    m = cs_mk (E_INT, cs_basic (es == 8 ? TY_ULLONG : TY_UINT), 0);
    m->val = es == 8 ? (long long) 0x8000000000000000ULL : 0x80000000LL;
    m->isval = 1;
    b = cs_binary ("^", c, m);
  }
  c = cs_mk1 (E_CAST, vt, 0, cs_mk1 (E_PAREN, b->t, 0, b));
  c->op = CK_BITCAST;
  return c;
}
static void cl_expr0 (struct cs_ex *n, struct cl_list *o)
{
  int k = n->k;
  if (k == E_UN && n->nk == 1 && cs_kind (n->t) == TY_VECTOR && (cl_name_is (n, "-") || cl_name_is (n, "~") || cl_name_is (n, "+"))) { cl_expr (cl_vec_unary (n), o); return; }
  /* (C++: a name of overloads that is not called means one by the type it goes to: Q5 has no choice of it yet) */
  if (k == E_REF && n->ovl) cl_fail ("the name of overloaded functions not called (its address):", cl_name_of (n));
  /* (C's complex values: their conversions and operators of their parts) */
  if ((k == E_ICE || k == E_CAST) && cl_cx_conv (n, o)) return;
  if (k == E_UN && cl_name_is (n, "!") && cl_cx_is (cl_k (n, 0)->t)) { cl_push (o, cl_n ("!")); cl_cx_truth (cl_k (n, 0), o); return; }
  if (k == E_BIN && n->nk == 2 && (cl_name_is (n, "&&") || cl_name_is (n, "||")) && (cl_cx_is (cl_k (n, 0)->t) || cl_cx_is (cl_k (n, 1)->t))) {
    long j = 0;
    while (j < 2) {
      struct cs_ex *x = cl_k (n, j);
      if (cl_cx_is (x->t)) cl_cx_truth (x, o); else cl_push (o, cl_nl (":", cl_ex (x)));
      if (j == 0) cl_push (o, cl_n (cl_name_of (n)));
      j++;
    }
    return;
  }
  if (k == E_COND && cl_cx_is (cl_k (n, 0)->t)) {
    cl_cx_truth (cl_k (n, 0), o);
    cl_push (o, cl_n ("?"));
    cl_operand (cl_k (n, 1), 4, 0, o);
    cl_push (o, cl_n (":"));
    cl_operand (cl_k (n, 2), 3, 1, o);
    return;
  }
  if (k == E_BIN && n->nk == 2) {
    char *bop = cl_name_of (n);
    if ((cl_eq (bop, "+") || cl_eq (bop, "-") || cl_eq (bop, "*") || cl_eq (bop, "/")) && cl_cx_is (n->t)) { cl_cx_bin (bop, cl_k (n, 0), cl_k (n, 1), n->t, o); return; }
    if ((cl_eq (bop, "==") || cl_eq (bop, "!=")) && (cl_cx_is (cl_k (n, 0)->t) || cl_cx_is (cl_k (n, 1)->t))) {
      struct cs_ty *ct = cl_k (n, 0)->t;
      if (!cl_cx_is (ct)) ct = cl_k (n, 1)->t;
      cl_cx_bin (bop, cl_k (n, 0), cl_k (n, 1), ct, o);
      return;
    }
  }
  if (k == E_UN && cl_name_is (n, "-") && cl_cx_is (n->t)) {
    struct cl_list *g = cl_l ();
    char *a;
    int ar;
    if (C->in_global) cl_fail ("complex arithmetic in a global's value", "-");
    cl_cx_tmp (cl_k (n, 0), n->t, g, &a, &ar);
    cl_cx_lit (n->t, cl_g2 ("-", cl_cx_part (a, 0, 0)), cl_g2 ("-", cl_cx_part (a, 0, 1)), g);
    cl_push (o, cl_nl (":", g));
    return;
  }
  if (k == E_CASS && cl_cx_is (cl_k (n, 0)->t)) {
    char *cop = cl_name_of (n);
    struct cl_list *v = cl_l ();
    long len = cstrlen (cop);
    if (len != 2 || cop[1] != '=' || !(cop[0] == '+' || cop[0] == '-' || cop[0] == '*' || cop[0] == '/')) cl_fail ("the complex operator", cop);
    if (!cl_pure (cl_k (n, 0))) cl_fail ("a complex compound assignment of an lvalue with effects", cop);
    cl_cx_bin (cl_copy ((unsigned char *) cop, 1), cl_k (n, 0), cl_k (n, 1), cl_k (n, 0)->t, v);
    cl_itemx (cl_k (n, 0), o);
    cl_push (o, cl_n ("="));
    cl_append (o, v);
    return;
  }

  if ((k == E_UN && cl_name_is (n, "&")) || k == E_SIZEOF) {
    if (k == E_SIZEOF) {

      struct cs_ty *t = n->lhsty;
      char *w = cl_name_of (n);
      if (!t) t = cl_k (n, 0)->t;
      if (cl_eq (w, "__alignof")) w = "alignof";
      /* (the alignment of a typedef aligned (N), which its type in ff does not carry: N, as gcc has it; malloc's
         tst-alloc_buffer, typedef char __attribute__ ((aligned (2))) char2, whose alignof char was 1) */
      if (cl_eq (w, "alignof")) {
        struct cs_ty *s = t;
        while (s && (s->k == TY_TYPEDEF || s->k == TY_TYPEOF) && !(s->k == TY_TYPEDEF && s->algn)) s = s->to;
        if (s && s->k == TY_TYPEDEF && s->algn) {
          struct cl_list *v = cl_l ();
          cl_push (v, cl_n (cl_num (s->algn)));
          cl_push (o, cl_cast_node (cl_ct (n->t), v));
          return;
        }
      }
      if (!n->lhsty && cl_eq (w, "sizeof") && cs_kind (t) == TY_ARRAY && cs_canon (t)->n == -2) {
        struct cs_ex *v = cl_strip (cl_k (n, 0));
        while (v->k == E_PAREN) v = cl_strip (cl_k (v, 0));
        if (v->k == E_REF) { struct cl_list *x = cl_ex (v); cl_push (o, cl_nl ("sizeof", x)); return; }
      }
      cl_push (o, cl_nl (w, cl_ct (t)));
      return;
    }
    {
      struct cs_ex *e = cl_k (n, 0), *s = cl_strip (e);
      cl_softfp (n);
      while (s->k == E_PAREN) s = cl_strip (cl_k (s, 0));
      if (C->in_global && s->k == E_IDX) {
        struct cs_ex *b = cl_k (s, 0), *i = cl_k (s, 1), *x = cl_strip (i);
        long long cv;
        if (cl_strip (b)->k == E_REF) {
          struct cl_list *l = cl_l (), *e0 = cl_ex (b);
          cl_append (l, e0);
          cl_push (l, cl_n ("+"));
          if (x->k == E_REF && x->d && x->d->k == DK_ENUMC && cl_has (&C->enumval, cl_dn (x->d))) cl_push (l, cl_num_node (cl_find (&C->enumval, cl_dn (x->d))->num));
          else if (cl_int_const (i, &cv)) cl_push (l, cl_num_node (cv));
          else cl_itemx (i, l);
          cl_push (o, cl_nl (":", l));
              return;
        }
      }
      /* (the address of a compound literal of a scalar, &(int){0x20}, in a function: a : holding its cast, then & address,
         the address of a temporary as ttpc makes it (as csema wrote short's already); an int's literal had no cast,
         32 / & address, ttpc: unknown name: 32 (misc's tst-syslog)) */
      if (s->k == E_CLIT && C->cur_fn && !C->has_cur_global && cs_is_scalar (s->t)) {
        struct cl_list *v = cl_l (), *g = cl_l (), *a = cl_l ();
        cl_init (cl_k (s, 0), v);
        if (!v->n) cl_push (v, cl_n ("0"));
        cl_push (g, cl_cast_node (cl_ct (s->t), v));
        cl_push (a, cl_nl (":", g));
        cl_push (o, cl_nl ("address", a));
        return;
      }
      cl_push (o, cl_nl ("address", cl_ex (e)));
      return;
    }
  }
  cl_softfp (n);
  /* (a 128-bit integer's initializer: ttpc reads a number there, -N all ones above it) */
  /* (a global's items read no global: a const integer of a number is that number, statx_generic's supported_flags of clear_flags) */
  if (C->in_global && k == E_ICE && n->op == CK_LVALUETORVALUE) {
    struct cs_ex *r = cl_p (cl_k (n, 0));
    if (r->k == E_REF && r->d && r->d->k == DK_VAR && (cs_quals (r->d->t) & Q_CONST) && r->d->init) {
      long long v;
      if (cl_int_const (cl_p (r->d->init), &v)) { cl_push (o, cl_n (cl_num (v))); return; }
    }
  }
  if (C->in_global && (k == E_BIN || k == E_UN || k == E_CAST || k == E_ICE || k == E_PAREN || k == E_INT) && (cs_kind (n->t) == TY_INT128 || cs_kind (n->t) == TY_UINT128) && !cs_quals (n->t)) {
    struct cl_v128 *v = cl_fold128 (n);
    if (!v) cl_fail ("a 128-bit integer's initializer that is no constant here", 0);
    cl_push (o, cl_128_node (v));
    return;
  }
  /* (a float16's or bfloat16's initializer: its bits, a number, what ttpc stores of a global; ttpc does no conversion at compile time) */
  if (C->in_global && (k == E_UN || k == E_CAST || k == E_ICE || k == E_PAREN || k == E_FLT || k == E_INT) && (cs_kind (n->t) == TY_FLOAT16 || cs_kind (n->t) == TY_BF16 || cs_kind (n->t) == TY_HALF) && !cs_quals (n->t)) {
    cl_push (o, cl_n (cl_f16_bits (n)));
    return;
  }
  /* (a fixed point global's initializer: a literal of its type, its value worked out from
     the literal's own (a fixed point or integer literal; c2ff's fixedlit)) */
  if (C->in_global && (k == E_CAST || k == E_ICE || k == E_PAREN) && cs_is_fix (n->t)) {
    struct cs_ex *v = cl_k (n, 0);
    int neg = 0;
    while (v->k == E_CAST || v->k == E_ICE || v->k == E_PAREN) v = cl_k (v, 0);
    if (v->k == E_UN && cl_name_is (v, "-")) { neg = 1; v = cl_k (v, 0); while (v->k == E_CAST || v->k == E_ICE || v->k == E_PAREN) v = cl_k (v, 0); }
    if (v->k == E_FLT) cl_fail ("a fixed point global of a floating literal (c2ff writes clang's text of it)", 0);
    if (v->k == E_FIX || v->k == E_INT) { cl_push (o, cl_n (cl_fix_lit (v, n->t, neg))); return; }
  }
  /* (fixed point's conversions, written: ttpc converts by the types it is given) */
  if (k == E_ICE && (n->op == CK_FIXEDPOINTCAST || n->op == CK_FIXEDPOINTTOFLOATING || n->op == CK_FLOATINGTOFIXEDPOINT || n->op == CK_FIXEDPOINTTOINTEGRAL || n->op == CK_INTEGRALTOFIXEDPOINT)) {
    struct cl_list *x = cl_l ();
    cl_itemx (cl_k (n, 0), x);
    cl_push (o, cl_cast_node (cl_ct (n->t), x));
    return;
  }
  if (k == E_FIX) { cl_push (o, cl_n (cl_fix_lit (n, n->t, 0))); return; }
  if (k == E_UN && cl_name_is (n, "-") && cl_k (n, 0)->k == E_FIX) { cl_push (o, cl_n (cl_fix_lit (cl_k (n, 0), cl_k (n, 0)->t, 1))); return; }
  if (k == E_UN && (cl_name_is (n, "++") || cl_name_is (n, "--") || cl_name_is (n, "post++") || cl_name_is (n, "post--")) && cs_is_fix (n->t)) cl_fail ("++ or -- of fixed point", 0);
  if (C->in_global && (k == E_BIN || k == E_UN || k == E_CAST || k == E_ICE) && cl_ftyp (cl_tword (n)) && cl_ldinside (n)) {
    struct cl_fv *v = cl_fold (n);
    if (v) {
      struct node *f = cl_femit (v, cl_tword (n));
      if (f) { cl_push (o, f); return; }
    }
  }
  if (k == E_ADDRLABEL) { cl_push (o, cl_n1 ("address", cl_n (cl_label_of (n->name, n->nlen, n->lk)))); return; }
  if (C->in_global && k == E_ICE && n->op == CK_ARRAYTOPOINTERDECAY) {
    struct cs_ex *s = cl_strip (cl_k (n, 0));
    if (s->k == E_MEM || s->k == E_IDX) { cl_push (o, cl_nl ("address", cl_ex (cl_k (n, 0)))); return; }
  }
  /* (of the function itself, not of its parentheses: make's FT_ENTRY's { (_func) }, a : group's address, which ttpc
     cannot compile in a global's item) */
  if (k == E_ICE && n->op == CK_FUNCTIONTOPOINTERDECAY) {
    struct cs_ex *f = cl_k (n, 0);
    int pp;
    while (f->k == E_PAREN && f->nk) f = cl_k (f, 0);
    pp = f->paren;
    if (f->k == E_REF) f->paren = 0;
    cl_push (o, cl_nl ("address", cl_ex (f)));
    f->paren = pp;
    return;
  }
  /* (an extern array that no C defines, cast to an integer: its address; it may be a label of asm, and a name of asm alone is a call in ff) */
  if (k == E_CAST && n->op == CK_POINTERTOINTEGRAL) {
    struct cs_ex *i = cl_k (n, 0);
    while (i->k == E_PAREN) i = cl_k (i, 0);
    if (i->k == E_ICE && i->op == CK_ARRAYTOPOINTERDECAY) {
      struct cs_ex *r = cl_strip (cl_k (i, 0));
      if (r->k == E_REF && r->d && r->d->k == DK_VAR && (!r->d->local || (r->d->sp && r->d->sp->sc == SC_EXTERN)) && !r->d->global && !cl_has (&C->var, cl_own (cl_dn (r->d)))) {
        struct cl_list *v = cl_l ();
        cl_push (v, cl_nl ("address", cl_ex (r)));
        cl_push (o, cl_cast_node (cl_ct (n->t), v));
        return;
      }
    }
  }
  /* (to and from a 128-bit integer, written: a word is no pair) */
  if (k == E_ICE && n->op == CK_INTEGRALCAST && (cs_kind (n->t) == TY_INT128 || cs_kind (n->t) == TY_UINT128 || cs_kind (cl_k (n, 0)->t) == TY_INT128 || cs_kind (cl_k (n, 0)->t) == TY_UINT128)) {
    struct cl_list *to = cl_ct (n->t), *from = cl_ct (cl_k (n, 0)->t);
    char *tj = cl_join (to), *fj = cl_join (from);
    if (!cl_eq (tj, fj)) {
      struct cl_list *x = cl_l ();
      cl_itemx (cl_k (n, 0), x);
      cl_push (o, cl_cast_node (to, x));
      return;
    }
  }
  if (C->target == 3 && k == E_ICE && n->op == CK_INTEGRALCAST) {
    struct cl_list *to = cl_ct (n->t), *from = cl_ct (cl_k (n, 0)->t);
    char *tj = cl_join (to), *fj = cl_join (from);
    if ((cl_eq (tj, "i64") || cl_eq (tj, "u64")) && !cl_eq (fj, "i64") && !cl_eq (fj, "u64")) {
      struct cl_list *x = cl_l ();
      cl_itemx (cl_k (n, 0), x);
      cl_push (o, cl_cast_node (to, x));
      return;
    }
  }
  /* (arm: a float from a double's literal, that literal as a float's: a double is a type in memory there, which a function that does not name it has no room for) */
  if (C->target == 3 && k == E_ICE && n->op == CK_FLOATINGCAST && cs_kind (n->t) == TY_FLOAT && !cs_quals (n->t) && cl_k (n, 0)->k == E_FLT) {
    struct cl_big *nn, *dd;
    cl_lit_ratio (cl_lit_text (cl_k (n, 0)), &nn, &dd);
    cl_push (o, cl_n (cl_hexfloat_of (nn, dd, "float")));
    return;
  }
  if (k == E_ICE && (n->op == CK_INTEGRALTOFLOATING || n->op == CK_FLOATINGTOINTEGRAL || n->op == CK_FLOATINGCAST)) {
    struct cs_ex *e = cl_strip (cl_k (n, 0));
    struct cl_list *x;
    if (C->in_global) {
      char *lit = cl_special_float (cl_k (n, 0), n);
      if (lit) { cl_push (o, cl_n (lit)); return; }
      if ((cl_isld (n) || cl_eq (cl_tword (n), "float128")) && e->k == E_FLT && (cl_eq (cl_tword (e), "float") || cl_eq (cl_tword (e), "double"))) {
        char *l;
        if (C->target == 3 || cl_eq (cl_tword (e), "double")) l = cl_ldround (cl_lit_text (e), 53, -1074, 1023);
        else l = cl_ldround (cl_lit_text (e), 24, -149, 127);
        if (cl_eq (cl_tword (n), "float128")) l = cl_with_suffix (l, "Q");
        cl_push (o, cl_n (l));
        return;
      }
      lit = cl_narrowlit (n, e);
      if (lit) { cl_push (o, cl_n (lit)); return; }
    }
    {
      struct cl_list *t = cl_ct (n->t);
      x = cl_l ();
      cl_itemx (cl_k (n, 0), x);
      cl_push (o, cl_cast_node (t, x));
    }
    return;
  }
  if ((k == E_ICE || k == E_CAST) && (n->op == CK_INTEGRALTOBOOLEAN || n->op == CK_POINTERTOBOOLEAN || n->op == CK_FLOATINGTOBOOLEAN)) {
    struct cs_ex *e = cl_k (n, 0);
    struct cl_list *x = cl_l ();
    char *zero = "0";
    if (n->op == CK_FLOATINGTOBOOLEAN) {
      if (cl_isld (e)) zero = cl_ldhexfloat ("0");
      else if (cl_eq (cl_tword (e), "float128")) zero = "0x0p+0Q";
      else zero = cl_cat ("0x0p+0", cs_pick (cl_eq (cl_tword (e), "float"), "f", ""));
    }
    cl_operand (e, cl_prec ("!="), 0, x);
    cl_push (x, cl_n ("!="));
    cl_push (x, cl_n (zero));
    cl_push (o, cl_nl (":", x));
    return;
  }
  if (k == E_ICE || k == E_CONST) { cl_expr (cl_k (n, 0), o); return; }
  if (k == E_PAREN) { cl_push (o, cl_nl (":", cl_ex (cl_k (n, 0)))); return; }
  if (k == E_INT) {
    int c = cs_kind (n->t);
    char *v = cs_is_signed (n->t) ? cl_num (n->val) : cl_unum ((unsigned long long) n->val);
    if (c == TY_UINT) { cl_push (o, cl_n1 ("U", cl_n (v))); return; }
    if (c == TY_LONG) { cl_push (o, cl_n1 ("L", cl_n (v))); return; }
    if (c == TY_ULONG) { cl_push (o, cl_n1 ("UL", cl_n (v))); return; }
    if (c == TY_LLONG) { cl_push (o, cl_n1 ("LL", cl_n (v))); return; }
    if (c == TY_ULLONG) { cl_push (o, cl_n1 ("ULL", cl_n (v))); return; }
    {
      struct cl_list *t = cl_ct (n->t);
      if (t->n == 1 && !cl_is (t->v[0], "int")) cl_push (o, cl_n1 ((char *) t->v[0]->text, cl_n (v)));
      else cl_push (o, cl_n (v));
    }
    return;
  }
  if (k == E_CHR) {
    long long v = n->val;
    if (v >= 2147483648LL && cs_kind (n->t) == TY_INT) v = v - 4294967296LL;
    cl_push (o, cl_num_node (v));
    return;
  }
  if (k == E_TRAIT) { cl_push (o, cl_num_node (n->val ? 1 : 0)); return; }
  /* (an imaginary literal, a floating one of a complex type: that type's value, its real part 0 (the user's form,
     2026-11-18: complex double / 0 / 4 is 4.0i)) */
  if (k == E_FLT && cs_kind (n->t) == TY_COMPLEX) {
    struct cs_ty *pt = cs_canon (n->t)->to;
    struct cs_ex *re = cs_mk (E_FLT, pt, 0), *im = cs_mk (E_FLT, pt, 0);
    struct node *z = alloc (sizeof (struct node));
    struct cl_list *x = cl_l ();
    z->len = 3;
    z->text = (unsigned char *) "0.0";
    re->src = z;
    im->src = n->src;
    cl_append (x, cl_ct (n->t));
    cl_expr (re, x);
    cl_expr (im, x);
    cl_push (o, cl_nl (":", x));
    return;
  }
  if (k == E_FLT) {
    if (cl_isld (n)) { cl_push (o, cl_n (cl_ldhexfloat (cl_lit_text (n)))); return; }
    if (cl_eq (cl_tword (n), "float128")) { cl_push (o, cl_n (cl_with_suffix (cl_ldround (cl_lit_text (n), 113, -16494, 16383), "Q"))); return; }
    /* (float16's: a double's, cast; ff has no other literal of it) */
    if (cs_kind (n->t) == TY_FLOAT16 || cs_kind (n->t) == TY_BF16) {
      struct cl_big *nn, *dd;
      struct cl_list *v = cl_l ();
      cl_lit_ratio (cl_lit_text (n), &nn, &dd);
      cl_push (v, cl_n (cl_hexfloat_of (nn, dd, "double")));
      cl_push (o, cl_cast_node (cl_ct (n->t), v));
      return;
    }
    cl_push (o, cl_n (cl_hexfloat (n)));
    return;
  }
  if (k == E_STR) { cl_string_value (n, o); return; }
  if (k == E_PREDEF) { cl_string_bytes (n->text, n->tlen, o); return; }
  if (k == E_REF && cl_inl_arg (n) && cl_inl_now->tmp[cl_inl_index (n)]) { cl_push (o, cl_n (cl_inl_now->tmp[cl_inl_index (n)])); return; }
  if (k == E_REF && cl_inl_arg (n)) {
    struct cl_inl *up = cl_inl_now;
    struct cl_list *v = cl_l ();
    cl_inl_now = up->up;
    cl_itemx (cl_inl_arg_of (up, n), v);
    cl_inl_now = up;
    cl_push (o, cl_nl (":", v));
    return;
  }
  if (k == E_REF) {
    struct cs_decl *d = n->d;
    char *nm = cl_dn (d);
    if (d->k == DK_ENUMC) { char *tag = cl_get (&C->enumof, nm); if (tag) cl_set (&C->wanttag, tag); }
    if (d->k == DK_VAR && d->global) { cl_push (o, cl_n (d->global)); return; }
    /* (C++, Q13: a static member named alone in a method of its class: its own name, ttpc's by the method's class) */
    if (n->bare && d->cls && d->mstatic) {
      cl_want (cl_own (nm));
      cl_push (o, cl_n (d->k == DK_FUNC ? cl_vmeth (d) : cl_sown (d)));
      return;
    }
    if (d->k == DK_VAR && !d->local && cl_has (&C->regvar, nm)) { cl_push (o, cl_n (cl_get (&C->regvar, nm))); return; }
    if (d->k == DK_FUNC || (d->k == DK_VAR && !d->local)) {
      char *g = cl_own (nm);
      cl_want (g);
      if (cl_wref (nm)) { cl_push (o, cl_n1 ("weak", cl_n (cl_ffname (g)))); return; }
      cl_push (o, cl_n (cl_ffname (g)));
      return;
    }
    /* (a global's item that is a constant of a one-byte enum named alone, C23's or C++'s enum E : u8: its value, as ttpc
       reads a word in a byte array as its text; a scoped enum's E::c is no text, Q14) */
    if (d->k == DK_ENUMC && C->in_global && cs_kind (d->t) == TY_ENUM && cs_canon (d->t)->rec->fixed && !cs_canon (d->t)->rec->scoped && !cs_canon (d->t)->rec->outer && cs_ty_size (d->t) == 1) {
      if (d->uns) cl_push (o, cl_n (cl_unum ((unsigned long long) d->val))); else cl_push (o, cl_num_node (d->val));
      return;
    }
    if (d->k == DK_ENUMC) {
      struct node *r = cl_n (cl_ffname (nm));
      struct cl_list *l = cl_get (&C->enumref, nm);
      if (!l) { l = cl_l (); cl_put (&C->enumref, nm, l); }
      if (C->cu) cl_put_new (&C->enumunit, nm, C->cu);
      cl_push (l, r);
      cl_push (o, r);
      return;
    }
    /* (a block's extern the unit declares weak and does not define is a weak reference too: uselocale's _nl_current_LC_COLLATE_used;
       also an array, apply_irel's __rela_iplt_start and __rela_iplt_end: ttpc's weak / name of an array is its address, where
       ttpc places it, else 0, fault 28) */
    if (d->k == DK_VAR && d->sc == SC_EXTERN && cl_wref (nm)) { cl_push (o, cl_n1 ("weak", cl_n (cl_ffname (nm)))); return; }
    cl_push (o, cl_n (d->cxdone == 2 ? nm : d->k == DK_PARAM || (d->k == DK_VAR && d->local) ? cl_dlname (d, nm) : cl_ffname (nm)));
    return;
  }
  if (k == E_OFFSETOF) { cl_offsetof (n, o); return; }
  if (k == E_BIN || k == E_CASS) {
    char *op = cl_name_of (n);
    struct cs_ex *l = cl_k (n, 0), *r = cl_k (n, 1);
    if (cl_eq (op, ",")) {
      struct cl_list *x = cl_l ();
      cl_itemx (l, x);
      cl_itemx (r, x);
      cl_push (o, cl_nl (":", x));
      return;
    }
    if (!cl_prec (op)) cl_fail ("the operator", op);
    /* (a program's global's item: a pointer plus or minus numbers, more than one or a number first, is the pointer
       and their sum: ttpc's gval folds an address and one number after it, and stopped on coreutils cat.c's
       line_buf + LINE_COUNTER_BUF_LEN - 8 and numfmt.c's 1 + zero_and_valid_suffixes, an address ttpc cannot work
       out) */
    if (C->in_global && C->treedefs.count && (cl_eq (op, "+") || cl_eq (op, "-")) && cs_kind (n->t) == TY_PTR) {
      struct cs_ex *x = n;
      long long off = 0, v;
      int steps = 0, first = 0;
      for (;;) {
        if (x->k != E_BIN || x->nk != 2 || !(cl_name_is (x, "+") || cl_name_is (x, "-")) || cs_kind (x->t) != TY_PTR) break;
        if (cs_kind (cl_k (x, 0)->t) == TY_PTR && cs_kind (cl_k (x, 1)->t) != TY_PTR && cs_eval (cl_k (x, 1), &v)) {
          if (cl_name_is (x, "-")) off -= v; else off += v;
          x = cl_strip (cl_k (x, 0));
        } else if (cl_name_is (x, "+") && cs_kind (cl_k (x, 1)->t) == TY_PTR && cs_kind (cl_k (x, 0)->t) != TY_PTR
                   && cs_eval (cl_k (x, 0), &v)) {
          off += v;
          x = cl_strip (cl_k (x, 1));
          first = 1;
        } else break;
        steps++;
      }
      if (steps > 1 || first) {
        cl_operand (x, cl_prec ("+"), 0, o);
        if (off < 0) { cl_push (o, cl_n ("-")); cl_push (o, cl_num_node (-off)); }
        else { cl_push (o, cl_n ("+")); cl_push (o, cl_num_node (off)); }
        return;
      }
    }
    cl_operand (l, cl_prec (op), 0, o);
    cl_push (o, cl_n (op));
    cl_operand (r, cl_prec (op), 1, o);
    return;
  }
  if (k == E_UN) {
    char *op = cl_name_of (n);
    struct cs_ex *e = cl_k (n, 0);
    /* (the result of a function of no C, an asm function's on aarch64, has no type for ttpc: cast) */
    if (cl_eq (op, "*") && C->target == 2) {
      struct cs_ex *c = e;
      while (c->k == E_ICE || c->k == E_PAREN) c = cl_k (c, 0);
      if (c->k == E_CALL) {
        struct cs_ex *f = cl_k (c, 0);
        while (f->k == E_ICE || f->k == E_PAREN) f = cl_k (f, 0);
        if (f->k == E_REF && f->d && !cl_has (&C->fn, cl_dn (f->d))) {
          struct cl_list *v = cl_l ();
          cl_itemx (e, v);
          cl_push (o, cl_n1 ("content", cl_cast_node (cl_ct (e->t), v)));
          return;
        }
      }
    }
    if (cl_eq (op, "*")) { cl_push (o, cl_nl ("content", cl_ex (e))); return; }
    if (cl_eq (op, "-") || cl_eq (op, "!") || cl_eq (op, "~")) { cl_push (o, cl_n (op)); cl_push (o, cl_atom (e)); return; }
    if (cl_eq (op, "++") || cl_eq (op, "--")) { cl_push (o, cl_n (op)); cl_push (o, cl_atom (e)); return; }
    if (cl_eq (op, "post++")) { cl_push (o, cl_atom (e)); cl_push (o, cl_n ("++")); return; }
    if (cl_eq (op, "post--")) { cl_push (o, cl_atom (e)); cl_push (o, cl_n ("--")); return; }
    if (cl_eq (op, "+") || cl_eq (op, "__extension__")) { cl_expr (e, o); return; }
    if (cl_eq (op, "__real")) { struct cl_list *x = cl_l (); cl_itemx (e, x); cl_push (o, cl_nl ("real", x)); return; }
    if (cl_eq (op, "__imag")) { struct cl_list *x = cl_l (); cl_itemx (e, x); cl_push (o, cl_nl ("imag", x)); return; }
    cl_fail ("the operator", op);
  }
  if (k == E_CAST) {
    if (C->in_global) { char *lit = cl_narrowlit (n, cl_strip (cl_k (n, 0))); if (lit) { cl_push (o, cl_n (lit)); return; } }
    {
      struct cl_list *t = cl_ct (n->t), *x = cl_l ();
      cl_itemx (cl_k (n, 0), x);
      cl_push (o, cl_cast_node (t, x));
    }
    return;
  }
  if (k == E_IDX || k == E_MEM) {
    struct cl_list *path = cl_l ();
    struct cs_ex *base = n;
    int bare = 0;
    for (;;) {
      if (base->k == E_MEM) {
        struct cs_ex *from = cl_strip (cl_k (base, 0));
        if (base->nlen) {
          struct cl_list *one = cl_l ();
          char *mn = base->d && base->d->cls ? cl_vmeth (base->d) : cl_ffname (cl_name_of (base));
          /* (C++, M2 Q18: a member named by its class, Shape::area) */
          if (base->qcls) mn = cl_cat3 (cl_tag (base->qcls), "::", mn);
          cl_push (one, cl_n (mn));
          cl_unshift (path, one);
        }
        /* (C++: a method named on an object is written by its name, the method itself wanted; a member named
           alone in a method is written alone, the path from it as its children: n, a / x) */
        if (base->d && base->d->cls) cl_want_m (base->d);
        if (base->bare) { bare = 1; break; }
        /* (-> on an array is its first element's field, arr->f: written arr / 0 / f, as a leaf after an
           array could be an index, a local of that name: fault 41's other side) */
        if (base->arrow && from->t && cs_canon (from->t)->k == TY_ARRAY) { struct cl_list *z = cl_l (); cl_push (z, cl_n ("0")); cl_unshift (path, z); }
        base = from;
        continue;
      }
      if (base->k == E_IDX) {
        struct cs_ex *s0 = cl_strip (cl_k (base, 0));
        if (s0->k == E_REF || s0->k == E_MEM || s0->k == E_IDX) {
          struct cl_list *ix = cl_l ();
          /* (an index into an array of a record, a typedef's anonymous one too, is in a : unless a number: a
             leaf there could be read as the element's field; liblzma's opts[pos_prev], fault 41) */
          struct cs_ty *ec = cs_canon (base->t);
          int isrec = cl_spelled_rec (base->t) || ec->k == TY_STRUCT || ec->k == TY_UNION;
          cl_itemx (cl_k (base, 1), ix);
          if ((ix->n > 1 || !cl_digit (ix->v[0]->text[0])) && !cl_is (ix->v[0], ":") && isrec) {
            struct node *h = cl_nl (":", ix);
            ix = cl_l ();
            cl_push (ix, h);
          }
          cl_unshift (path, ix);
          base = s0;
          continue;
        }
      }
      break;
    }
    if (bare) {
      struct node *h = path->v[0];
      long q = 1;
      while (q < path->n) { nd_add (h, path->v[q]); q++; }
      cl_push (o, h);
      return;
    }
    while (base->k == E_PAREN) base = cl_strip (cl_k (base, 0));
    /* (C++, M2 Q18: a base subobject alone, q's Shape: the object itself, ttpc converts it) */
    if (!path->n && base != n) { cl_expr (base, o); return; }
    if (base->k == E_REF && path->n) {
      struct cl_list *b = cl_ex (base);
      cl_add_all (b->v[0], path);
      cl_append (o, b);
      return;
    }
    if (path->n && base != n) {
      struct cl_list *b = cl_ex (base);
      struct node *h;
      if (b->n > 1) { struct node *w = cl_nl (":", b); b = cl_l (); cl_push (b, w); }
      h = b->v[0];
      /* (C++: a method's call, its path written (a / g / ., : / o * pointer . g ., : / o * pointer . m 5), then the
         path from its value goes on in the same node: its own . ends the call (one added after arguments), then the
         fields, as cxxmeth.pl reads a / f / . / g / . / n; gap 6a) */
      if (cl_mcall (base)) {
        struct node *z = h->count ? h->kids[h->count - 1] : 0;
        if (!(z && !z->count && cl_is (z, "."))) nd_add (h, cl_n ("."));
        cl_add_all (h, path);
        cl_append (o, b);
        return;
      }
      /* (a call without arguments through a pointer, x / . (OpenSSL's pmeth_func_cmp, ((**b) ())->pkey_id: b / * pointer / .):
         the call one node in a :, then the path, : / (x / .) / . / f; its own . and the path's side by side were the
         variable's path, ttpc "unknown name: pkey_id") */
      if (cl_cutok (h) != h) {
        h = cl_cutok (h);
        b = cl_l ();
        cl_push (b, h);
      }
      nd_add (h, cl_n ("."));
      cl_add_all (h, path);
      cl_append (o, b);
      return;
    }
    if (k == E_IDX && base == n) {
      struct cl_list *x = cl_ex (cl_k (n, 0));
      cl_push (x, cl_n ("+"));
      cl_push (x, cl_atom (cl_k (n, 1)));
      cl_push (o, cl_n1 ("content", cl_nl (":", x)));
      return;
    }
    cl_fail ("a path from that", 0);
  }
  if (k == E_CALL) { cl_call (n, o); return; }
  if (k == E_ATOMIC) {
    struct cl_list *t = cl_ct (n->t);
    char *j = cl_join (t);
    /* (the value is cast to its type: ttpc takes an asm function's value for a long, so arm's u32 (tst-sem15's
       atomic_load_relaxed (&isem->value) >> 1 was -1, gcc's 2147483647), a 64-bit target's u64 were signed, and
       a 64-bit target's u32 was a long: start_thread's atomic_exchange_acquire (&pd->setxid_futex, 0) == -2 was
       false, its futex_wake was left out and setgroups with a second thread waited for ever) */
    if (cl_eq (j, "void")) { cl_atomic (n, o); return; }
    {
      struct cl_list *v = cl_l ();
      cl_atomic (n, v);
      cl_push (o, cl_cast_node (t, v));
    }
    return;
  }
  if (k == E_VAARG) {
    struct cl_list *x = cl_l ();
    cl_itemx (cl_k (n, 0), x);
    cl_append (x, cl_ct (n->t));
    cl_push (o, cl_nl ("va_arg", x));
    return;
  }
  if (k == E_BCOND) {
    cl_operand (cl_k (n, 0), 4, 0, o);
    cl_push (o, cl_n ("?"));
    cl_push (o, cl_n (":"));
    cl_operand (cl_k (n, 3), 3, 1, o);
    return;
  }
  if (k == E_COND) {
    cl_operand (cl_k (n, 0), 4, 0, o);
    cl_push (o, cl_n ("?"));
    cl_operand (cl_k (n, 1), 4, 0, o);
    cl_push (o, cl_n (":"));
    /* (a long chain of conditionals in a :, a node holding 255: gnulib base64.c's B64 (x), a ? : of each
       of the 64 letters, an item of a table; a short one as it was, in a row) */
    {
      struct cl_list *t = cl_l ();
      cl_operand (cl_k (n, 2), 3, 1, t);
      if (t->n > 200) cl_push (o, cl_nl (":", t)); else cl_append (o, t);
    }
    return;
  }
  if (k == E_STMTX) {
    int found = 0;
    cl_syscall (n->st, o, &found);
    if (found) return;
    {
      struct cl_list *x = cl_l ();
      cl_body (n->st, x);
      cl_push (o, cl_nl (":", x));
    }
    return;
  }
  if (k == E_CONSTRUCT) {
    /* (C++: a temporary of a class its constructor builds, F / fd, Q2's value form) */
    struct cl_list *a = cl_l ();
    long q = 0;
    while (q < n->nk) { cl_arg (cl_k (n, q), a); q++; }
    cl_want_structors (n->t, n->d);
    { struct cl_list *one = cl_l (); cl_push (one, cl_n (cl_vmeth (n->d))); cl_unshift (a, one); }
    cl_push (o, cl_nl ("construct", a));
    return;
  }
  /* (C++, Q23a (a) of 2027-01-01: dynamic cast / T / * pointer, then the value, beside Q11's static cast (a cast down, across
     or to void *: one up is static cast, cx_dynamic_cast); typeid / T (the type, cv and references left out) or typeid
     holding the value (an object of a dynamic class, known when the program runs); ttpc makes the type_infos) */
  if (k == E_DYNCAST) {
    struct cl_list *t;
    if (n->lv) cl_fail ("dynamic_cast to a reference", 0);
    t = cl_ct (n->t);
    cl_append (t, cl_ex (cl_k (n, 0)));
    cl_push (o, cl_nl ("dynamic cast:", t));
    return;
  }
  if (k == E_TYPEID) {
    /* (the value one item, as a call's argument: a member after it, typeid (*p).name (), reads as after a call's,
       typeid / p / * pointer / . / name / .) */
    struct cl_list *v = cl_l ();
    if (n->op) cl_itemx (cl_k (n, 0), v);
    cl_push (o, cl_nl ("typeid", n->op ? v : cl_ct (n->resty)));
    return;
  }
  if (k == E_NEW || k == E_DELETE) {
    /* (C++, Q10: new / Buf int / 7, new / int / 5, new array / Buf / 3 / items, new in / place / Buf int / 9, delete / b,
       delete array / a: ttpc makes the calls; the operator function, constructors and destructor they call are wanted
       here, so that the tree has them) */
    struct cl_list *a = cl_l ();
    struct cs_rec *r = cx_class_with (n->resty, 0);
    long q = 0;
    char *w = k == E_NEW ? cs_pick (n->op == 1, "new array", cs_pick (n->op == 2, "new in", "new")) : cs_pick (n->op == 1, "delete array", "delete");
    if (n->d) cl_want (cl_own (cl_dn (n->d)));
    if (r) {
      struct cs_decl *x = cx_structor_of (r, 3);
      if (x) cl_want_m (x);
    }
    if (k == E_DELETE) { cl_arg (cl_k (n, 0), a); cl_push (o, cl_nl (w, a)); return; }
    if (n->op == 2) { cl_arg (cl_k (n, 0), a); q = 1; }
    if (n->op == 1) {
      cl_append (a, cl_ct (n->resty));
      cl_arg (cl_k (n, 0), a);
      q = 1;
      /* (a class's items each built by a constructor, the one without parameters where they are fewer than the count:
         wanted) */
      if (cx_class_with (n->resty, 2)) {
        long i = 0;
        struct cs_rec *rc = cx_class_with (n->resty, 2);
        while (i < rc->nmeth) { if (rc->meth[i]->mkind == 2 && rc->meth[i]->np == 0) cl_want_m (rc->meth[i]); i++; }
      }
    }
    /* (the type, but where its item is a class value, which names it: new / Buf int / 7; or a literal of a class without
       a constructor, new window { 7 }, the user's (b) of 2027-01-01: the literal, which names it too, new / window / 7 / 0,
       the items right after the type as a literal's, its fields in order, a missing one 0) */
    else if (!(q < n->nk && (cl_k (n, q)->k == E_CONSTRUCT || cl_strip (cl_k (n, q))->k == E_CLIT))) cl_append (a, cl_ct (n->resty));
    while (q < n->nk) { cl_arg (cl_k (n, q), a); q++; }
    cl_push (o, cl_nl (w, a));
    return;
  }
  if (k == E_CLIT) {
    struct cs_ex *il = cl_k (n, 0);
    if (C->has_cur_global) {
      char *g;
      struct cs_ex *lit = il;
      struct cs_decl *d = alloc (sizeof (struct cs_decl));
      struct cl_ent *ent = cl_make (&C->literals, C->cur_global);
      ent->num = ent->num + 1;
      g = cl_cat3 (cl_ffname (C->cur_global), " literal ", cl_num (ent->num));
      d->k = DK_VAR;
      /* (F-34 (A), L1: a compound literal of file scope has no linkage: static) */
      d->sc = SC_STATIC;
      d->t = n->t;
      d->init = lit;
      cl_out (cl_decl (d, 1, g));
      cl_push (o, cl_n (g));
      return;
    }

    if (C->cur_fn && cl_anon_union_init (il) && cl_const_init (il)) {
      char *g;
      struct cs_decl *d = alloc (sizeof (struct cs_decl));
      struct cl_ent *ent = cl_make (&C->literals, C->cur_fn);
      ent->num = ent->num + 1;
      g = cl_cat3 (cl_ffname (C->cur_fn), " literal ", cl_num (ent->num));
      d->k = DK_VAR;
      /* (F-34 (A), L1: a compound literal of file scope has no linkage: static) */
      d->sc = SC_STATIC;
      d->t = n->t;
      d->init = il;
      cl_out (cl_decl (d, 1, g));
      cl_push (o, cl_n (g));
      return;
    }
    {
      struct cl_list *t = cl_ct (n->t), *i = cl_l ();
      char *h = (char *) t->v[0]->text;
      struct cl_list *ivo = cl_iv_out;
      if (n != cl_iv_top) cl_iv_out = 0;
      if (cl_eq (h, "array") || cl_eq (h, "vector")) {
        struct node *a = cl_n (h);
        long j = 1;
        while (j < t->n) { nd_add (a, t->v[j]); j++; }
        cl_init (il, i);
        cl_iv_out = ivo;
        cl_add_all (a, i);
        cl_push (o, a);
        return;
      }
      if (t->n != 1 || !(!cl_scalar_word (h) || (!cl_eq (h, "address") && !cl_eq (h, "array")))) cl_fail ("a compound literal of that type", 0);
      cl_init (il, i);
      cl_iv_out = ivo;
      if (!i->n) cl_push (i, cl_n ("0"));
      cl_push (o, cl_nl (h, i));
    }
    return;
  }
  /* C11's _Generic: generic / x / an association per type (its type words and a colon, holding its value) / default: */
  if (k == E_GENERIC) {
    struct cl_list *g = cl_l ();
    long q = 0;
    struct cs_ex *x0 = cl_k (n, 0);
    /* (a conditional, gnulib's string.h macros' 1 ? (s) : (void *) 99: its C type, a cast to it, where ttpc
       types a ? : by its first value's: time_rz.c's strchr of a char *, no association of char *) */
    if (cl_strip (x0)->k == E_COND) { struct cl_list *c = cl_l (); cl_push (c, cl_cast_node (cl_ct (x0->t), cl_ex (x0))); cl_push (g, cl_nl (":", c)); }
    else cl_push (g, cl_atom (x0));
    while (q < n->nk - 1) {
      char *w = "default:";
      long p = 1;
      int again = 0;
      if (n->tys[q]) w = cl_cat (cl_join (cl_ct (n->tys[q])), ":");
      /* (an association of a type an earlier one has in ff is never taken: x86_64's _Float32 after float, _Float64x after long double) */
      while (p < g->n) { if (cl_eq (cl_txt (g->v[p]), w)) again = 1; p++; }
      if (!again) cl_push (g, cl_nl (w, cl_ex (cl_k (n, q + 1))));
      q++;
    }
    cl_push (o, cl_nl ("generic", g));
    return;
  }
  cl_fail ("the expression of kind", cl_num (k));
}

/* a byte's item of a global's array that is an enum constant: its number (glibc
   nss's per_database_defaults): a leaf there is text to ttpc, whatever it names
   (charitem.pl); a char's own, a local's or a global's, ttpc takes as the
   constant (enumtext.pl: gnulib modechange.c's char flag = MODE_COPY_EXISTING,
   charenum-check) */
static int cl_char_enum (struct cs_ex *n, struct cl_list *o)
{
  struct cs_ex *x = cl_strip (n);
  if (!(cs_kind (n->t) == TY_CHAR || cs_kind (n->t) == TY_SCHAR || cs_kind (n->t) == TY_UCHAR)) return 0;
  while (x->k == E_PAREN || x->k == E_ICE) x = cl_strip (cl_k (x, 0));
  if (x->k != E_REF || !x->d || x->d->k != DK_ENUMC) return 0;
  if (x->d->uns) cl_push (o, cl_n (cl_unum ((unsigned long long) x->d->val))); else cl_push (o, cl_num_node (x->d->val));
  return 1;
}
static void cl_init_item (struct cs_ex *n, struct cl_list *o);
/* (F-37: a brace list's item of a vector type that is an expression, not a variable, a member, an index or a *: ttpc's item
   list takes a : there as the vector's own items, as it does for a struct, and there is no one-value form in it. So csema
   writes it in a temporary of the function before the declaration, __iv_N: T value, and its name as the item, a copy. The
   statement before the declaration is where its initializer is evaluated (a goto or a case past the declaration passes the
   temporary too; a for's first clause is the for's); its items before that one go to temporaries too, in their order, so the
   order of their effects stays C's as gcc evaluates it. A compound literal in an expression has no such place: csema stops
   there, as for a static's value, which is constant) */
static int cl_inlined_call (struct cs_ex *e);
static int cl_iv_needs (struct cs_ex *n)
{
  struct cs_ex *s = cl_strip (n);
  while (s->k == E_PAREN && s->nk) s = cl_strip (cl_k (s, 0));
  if (cs_kind (n->t) != TY_VECTOR) return 0;
  if (s->k == E_REF || s->k == E_MEM || s->k == E_IDX || (s->k == E_UN && cl_name_is (s, "*")) || s->k == E_CLIT) return 0;
  if (s->k == E_CALL && !cl_inlined_call (s)) return 0;
  return 1;
}
/* (an item as csema wrote it that is no one value there: more than one node, or a :) */
static int cl_iv_bad (struct cs_ex *n, struct cl_list *e) { return cs_kind (n->t) == TY_VECTOR && (e->n != 1 || cl_is (e->v[0], ":")); }
static int cl_iv_lit (struct cs_ex *n)
{
  struct cs_ex *s = cl_strip (n);
  long long v;
  while (s->k == E_PAREN && s->nk) s = cl_strip (cl_k (s, 0));
  return s->k == E_FLT || s->k == E_IVI || cl_int_const (s, &v) || cl_bare_string (n);
}
/* the items of an initializer in their order, its lists' items in theirs */
static void cl_iv_items (struct cs_ex *e, struct cl_list *l)
{
  struct cs_ex *s = cl_strip (e);
  long i = 0;
  if (s->k == E_INIT) { while (i < s->nk) { cl_iv_items (cl_k (s, i), l); i++; } return; }
  cl_push (l, (struct node *) e);
}
/* a local's initializer: its items that go to temporaries (cl_iv_set), the last vector expression's and the ones before it */
static void cl_iv_mark (struct cs_ex *init)
{
  struct cl_list *l = cl_l ();
  struct cs_ex *s;
  long i = 0, last = -1;
  cl_iv_n = 0;
  cl_iv_top = 0;
  if (!init) return;
  s = cl_strip (init);
  while (s->k == E_PAREN && s->nk) s = cl_strip (cl_k (s, 0));
  if (s->k == E_CLIT) { cl_iv_top = s; s = cl_k (s, 0); }
  if (cl_strip (s)->k != E_INIT) return;
  cl_iv_items (s, l);
  while (i < l->n) { if (cl_iv_needs ((struct cs_ex *) l->v[i])) last = i; i++; }
  if (last < 0) return;
  cl_iv_set = alloc ((last + 1) * sizeof (struct cs_ex *));
  i = 0;
  while (i <= last) { struct cs_ex *x = (struct cs_ex *) l->v[i]; if (!cl_iv_lit (x)) cl_iv_set[cl_iv_n++] = x; i++; }
}
static int cl_iv_has (struct cs_ex *n) { long i = 0; while (i < cl_iv_n) { if (cl_iv_set[i] == n) return 1; i++; } return 0; }
/* an item to its temporary: __iv_N: its type, its value (written as the __ia_ temporaries'), the name the item */
static void cl_iv_temp (struct cs_ex *n, struct cl_list *done, struct cl_list *o)
{
  struct cl_list *x = cl_l (), *it = cl_l ();
  char *nm, *tj = cl_join (cl_ct (n->t));
  cl_iv_count = cl_iv_count + 1;
  nm = cl_cat ("__iv_", cl_num (cl_iv_count));
  cl_append (x, cl_ct (n->t));
  if (done) cl_append (it, done); else cl_itemx (n, it);
  cl_vec_one (n->t, it);
  if (cl_textj (tj) && it->n && (!it->v[0]->count || cl_is (it->v[0], "content") || cl_is (it->v[0], "address"))) cl_push (x, cl_nl (":", it));
  else cl_append (x, it);
  cl_push (cl_iv_out, cl_nl (cl_cat (nm, ":"), x));
  cl_push (o, cl_n (nm));
}
static void cl_init_items (struct cs_ex *l, struct cl_list *o)
{
  long nk = l->nk, i = 0;

  while (nk > 0 && l->kid[nk - 1]->k == E_IVI) nk--;

  if (l->fd && cs_kind (l->t) == TY_UNION) {
    struct cs_field *f = cs_canon (l->t)->rec->first;
    while (f && f != l->fd) {
      struct cl_list *t = cl_ct (f->t);
      if ((t->n == 1 && cl_scalar_word ((char *) t->v[0]->text)) || cl_is (t->v[0], "address")) cl_push (o, cl_n ("0"));
      else cl_push (o, cl_n (":"));
      f = f->nxt;
    }
  }
  while (i < nk) { cl_init_item (cl_k (l, i), o); i++; }
}
static void cl_init_item (struct cs_ex *n, struct cl_list *o)
{
  struct cs_ex *s = cl_strip (n), *str;
  if (s->k == E_INIT) {
    struct cl_list *x = cl_l (), *g = cl_l ();
    cl_init_items (s, x);
    cl_grouped (255, x, g);
    cl_push (o, cl_nl (":", g));
    return;
  }
  str = cl_bare_string (n);
  if (str) {
    struct cl_list *x = cl_l (), *g = cl_l ();
    cl_array_text (str, x);
    cl_grouped (255, x, g);
    cl_push (o, cl_nl (":", g));
    return;
  }
  if (s->k == E_IVI) {
    struct cl_list *t = cl_ct (s->t);
    if ((t->n == 1 && cl_scalar_word ((char *) t->v[0]->text)) || cl_is (t->v[0], "address") || cs_kind (s->t) == TY_ENUM) cl_push (o, cl_n ("0"));
    else cl_push (o, cl_n (":"));
    return;
  }
  if (cl_iv_out && cl_iv_has (n)) { cl_iv_temp (n, 0, o); return; }
  if (cl_char_enum (n, o)) return;
  {
    struct cl_list *e = cl_l ();
    cl_itemx (n, e);
    if (cl_iv_bad (n, e)) {
      if (!cl_iv_out) cl_fail ("a vector's item that is an expression, in a compound literal inside an expression or in a static's value: no place for its temporary (F-37)", 0);
      cl_iv_temp (n, e, o);
      return;
    }
    /* a byte's item that is a leaf naming a variable (grep's char eolbytes[3]
       = { 0, eolbyte, 0 }): in a : , since to ttpc a leaf item of a char
       array is its text, whatever it names; a number stays a leaf */
    if (e->n == 1 && cl_leaf (e->v[0]) && !cl_reads_number (cl_txt (e->v[0]))
        && (cs_kind (n->t) == TY_CHAR || cs_kind (n->t) == TY_SCHAR || cs_kind (n->t) == TY_UCHAR || cs_kind (n->t) == TY_BOOL)) {
      cl_push (o, cl_nl (":", e));
      return;
    }
    cl_push (o, cl_one (e));
  }
}
static void cl_init (struct cs_ex *n, struct cl_list *o)
{
  struct cs_ex *s = cl_strip (n), *str;
  if (s->k == E_INIT && s->nk == 1) {
    str = cl_bare_string (cl_k (s, 0));
    if (str) { cl_array_text (str, o); return; }
  }
  if (s->k == E_INIT) { cl_init_items (s, o); return; }
  str = cl_bare_string (n);
  if (str) { cl_array_text (str, o); return; }
  {
    struct cl_list *e = cl_l ();
    cl_itemx (n, e);
    cl_vec_one (n->t, e);
    cl_append (o, e);
  }
}
static struct node *cl_align_node (int has, long long v)
{
  if (!has) return 0;
  return cl_n1 ("align", cl_num_node (v));
}

/* the reference to a name in a count's expression (cs_ty's countx): the one declaration of that name there */
static struct cs_ex *cl_count_ref (struct cs_ex *e, char *nm)
{
  long i = 0;
  if (!e) return 0;
  if (e->k == E_REF && e->d && cl_eq (cl_dn (e->d), nm)) return e;
  while (i < e->nk) {
    struct cs_ex *f = cl_count_ref (e->kid[i], nm);
    if (f) return f;
    i++;
  }
  return 0;
}
/* a number's text as clang's type prints it, in decimal; c2ff.pl stops on a suffix */
static char *cl_count_num (char *s)
{
  long long v = 0;
  long i = 0;
  int base = 10;
  if (cl_all_digits (s) && (s[0] != '0' || !s[1])) return s;
  if (s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) { base = 16; i = 2; }
  else if (s[0] == '0') base = 8;
  while (s[i]) {
    int dg = -1;
    if (s[i] >= '0' && s[i] <= '9') dg = s[i] - '0';
    else if (s[i] >= 'a' && s[i] <= 'f') dg = s[i] - 'a' + 10;
    else if (s[i] >= 'A' && s[i] <= 'F') dg = s[i] - 'A' + 10;
    if (dg < 0 || dg >= base) cl_fail ("the count of a variable-length array of a number", s);
    v = v * base + dg;
    i++;
  }
  return cl_num (v);
}
/* as c2ff.pl's vla_count: names, numbers, calls, parentheses and + - * / % < > <= >= == != ?:, as ff infix, which reads them as C does; anything else stops */
static void cl_vla_count (struct node *p, struct cs_ex *ce, struct cl_list *o)
{
  long par = c_parens_of (p);
  struct cl_list *x = cl_l ();
  if (p->count == 0) {
    char *s = nd_cstr (p);
    if (s[0] == '"' || s[0] == '\'') cl_fail ("the count of a variable-length array", s);
    if (cl_alpha (s[0])) {
      struct cs_ex *r = cl_count_ref (ce, s);
      if (!r) cl_fail ("the count of a variable-length array: no such name", s);
      cl_expr (r, x);
    }
    else cl_push (x, cl_n (cl_count_num (s)));
  } else if (cs_is (p, "sizeof") && p->count == 1 && (cs_is (p->kids[0], "str") || (!p->kids[0]->count && p->kids[0]->text[0] == '"'))) {
    struct cs_ex *e = cs_ex_of (p->kids[0]);
    cl_push (x, cl_num_node (cs_canon (e->t)->n));
  } else if (p->count == 2 && (cs_is (p, "+") || cs_is (p, "-") || cs_is (p, "*") || cs_is (p, "/") || cs_is (p, "%") || cs_is (p, "<") || cs_is (p, ">") || cs_is (p, "<=") || cs_is (p, ">=") || cs_is (p, "==") || cs_is (p, "!="))) {
    cl_vla_count (p->kids[0], ce, x);
    cl_push (x, cl_n (nd_cstr (p)));
    cl_vla_count (p->kids[1], ce, x);
  } else if (cs_is (p, "?") && p->count == 3) {
    /* (a ?: in the middle of another, without parentheses, c2ff.pl stops on) */
    if (cs_is (p->kids[1], "?") && !c_parens_of (p->kids[1])) cl_fail ("the count of a variable-length array: ?: in ?:", 0);
    cl_vla_count (p->kids[0], ce, x);
    cl_push (x, cl_n ("?"));
    cl_vla_count (p->kids[1], ce, x);
    cl_push (x, cl_n (":"));
    cl_vla_count (p->kids[2], ce, x);
  } else if (cs_is (p, "()") && p->count >= 1 && p->kids[0]->count == 0 && cl_alpha (p->kids[0]->text[0]) && !c_parens_of (p->kids[0])) {
    /* a call, as cl_call's of a function by its name */
    struct cl_list *args = cl_l ();
    char *nm = nd_cstr (p->kids[0]);
    struct cs_ex *f = cl_count_ref (ce, nm);
    long i = 1;
    if (!f || !f->d || f->d->k != DK_FUNC) cl_fail ("the count of a variable-length array: a call of what is no function", nm);
    while (i < p->count) {
      struct cl_list *y = cl_l ();
      cl_vla_count (p->kids[i], ce, y);
      if (y->n == 1) cl_append (args, y); else cl_push (args, cl_nl (":", y));
      i++;
    }
    if (cl_starts (nm, "__builtin_mem") || cl_starts (nm, "__builtin_str") || cl_starts (nm, "__builtin_stp")) nm = nm + 10;
    if (cl_starts (nm, "__builtin_")) cl_fail ("the count of a variable-length array: the builtin", nm);
    nm = cl_own (nm);
    cl_want (nm);
    cl_push (x, cl_nl (cl_ffname (nm), args));
  } else if (cs_is (p, "[]") && p->count == 2 && p->kids[0]->count == 0 && cl_alpha (p->kids[0]->text[0]) && !c_parens_of (p->kids[0])) {
    /* (an element of an array by its name, line_lengths[lineno] (malloc's tst-interpose run_tests): the array's ff
       name called with the index, as ff indexes: xs i) */
    struct cs_ex *r = cl_count_ref (ce, nd_cstr (p->kids[0]));
    struct cl_list *b = cl_l (), *y = cl_l (), *ix = cl_l ();
    if (!r) cl_fail ("the count of a variable-length array: no such name", nd_cstr (p->kids[0]));
    cl_expr (r, b);
    if (b->n != 1 || b->v[0]->count) cl_fail ("the count of a variable-length array: an element of", nd_cstr (p->kids[0]));
    cl_vla_count (p->kids[1], ce, y);
    if (y->n == 1) cl_append (ix, y); else cl_push (ix, cl_nl (":", y));
    cl_push (x, cl_nl (cl_txt (b->v[0]), ix));
  } else if ((cs_is (p, ".") || cs_is (p, "->")) && p->count == 2 && p->kids[0]->count == 0 && cl_alpha (p->kids[0]->text[0]) && !c_parens_of (p->kids[0]) && p->kids[1]->count == 0 && cl_alpha (p->kids[1]->text[0])) {
    /* (a field of a record, or of what a pointer points to, by their names, attr.mq_msgsize (rt's tst-mqueue3 fct):
       the path, the name with the field under it, as ff reads both: attr / mq_msgsize) */
    struct cs_ex *r = cl_count_ref (ce, nd_cstr (p->kids[0]));
    struct cl_list *b = cl_l (), *f = cl_l ();
    if (!r) cl_fail ("the count of a variable-length array: no such name", nd_cstr (p->kids[0]));
    cl_expr (r, b);
    if (b->n != 1 || b->v[0]->count) cl_fail ("the count of a variable-length array: a field of", nd_cstr (p->kids[0]));
    cl_push (f, cl_n (cl_ffname (nd_cstr (p->kids[1]))));
    cl_push (x, cl_nl (cl_txt (b->v[0]), f));
  } else cl_fail ("the count of a variable-length array of that form", nd_cstr (p));
  while (par > 0) { struct node *h = cl_nl (":", x); x = cl_l (); cl_push (x, h); par--; }
  cl_append (o, x);
}
static int cl_holds_addrlabel (struct cs_ex *e)
{
  long i = 0;
  if (!e) return 0;
  if (e->k == E_ADDRLABEL) return 1;
  while (i < e->nk) { if (cl_holds_addrlabel (e->kid[i])) return 1; i++; }
  return 0;
}
static struct node *cl_decl (struct cs_decl *v, int global, char *name)
{
  struct cl_list *t, *i = cl_l (), *tls = cl_l (), *all = cl_l ();
  int saved = C->in_global;
  struct cs_ex *init = 0;
  char *j, *nm;
  struct cs_ty *vc = cs_canon (v->t);
  if (name) nm = name; else if (v->cxdone == 2) nm = cl_dn (v); else nm = global ? cl_ffname (cl_dn (v)) : cl_dlname (v, cl_dn (v));
  long long vcv;
  if (!global && vc->k == TY_ARRAY && vc->n == -2 && vc->count && !cl_vla_const (vc, &vcv)) {
    struct cl_list *c = cl_l (), *x = cl_l ();
    cl_vla_count (vc->count, vc->countx, c);
    cl_w (x, "array");
    cl_ctype (vc->to, x);
    if (c->n > 1 || !cl_all_digits ((char *) c->v[0]->text)) cl_push (x, cl_nl (":", c));
    else cl_append (x, c);
    return cl_nl (cl_cat (nm, ":"), x);
  }
  t = cl_ct (v->t);
  j = cl_join (t);
  /* (C++: a global built by one of overloaded constructors: the variant where the type is, g: / Fd int / 5, the user's
     choice of 2026-12-14) */
  if (global && v->ctor && cx_named_by_types (v->ctor)) {
    if (t->n != 1) cl_fail ("not yet: a global of a class whose type is more than its name, built by one of overloaded constructors:", nm);
    t->v[0] = cl_n (cl_vmeth (v->ctor));
  }
  if (v->init) { v->init = cl_p (v->init); init = v->init; }
  C->in_global = global;
  if (init) cl_init (init, i);
  /* (C++, Q17's follow-ups: a constexpr object its constructor built while csema compiled: the mark fields, then its
     fields' values, origin: / constexpr / Pt / fields / 2 / 2) */
  if (v->cfields) { struct cl_list *f = cl_l (); cl_push (f, cl_n ("fields")); cl_append (f, i); i = f; }
  /* (C++: a variable of a class with a constructor: the constructor's arguments its items, f: / F / 3) */
  /* (a global's argument that is more than a leaf, or a call, in a :, run at program start: g: / F / (: / make / 1), the user's choice) */
  if (v->ctor) {
    long q = 0;
    while (q < v->ncargs) {
      struct cl_list *a = cl_l ();
      cl_arg (v->cargs[q], a);
      if (global && (a->n > 1 || a->v[0]->count || cl_strip (v->cargs[q])->k == E_CALL)) { struct node *h = cl_nl (":", a); a = cl_l (); cl_push (a, h); }
      cl_append (i, a);
      q++;
    }
  }
  cl_want_structors (v->t, v->ctor);
  /* (C++: a class's local is built and destroyed by the calls cx_locals writes, Q5's 1B) */
  if (!global && v->local && v->sc != SC_STATIC && v->sc != SC_EXTERN && cx_class_with (v->t, 0) && !v->cxdone) cl_fail ("not yet: a local of a class with a constructor or destructor here (in a statement expression?):", nm);
  if (!global && !i->n && init && cl_strip (init)->k == E_INIT) cl_push (i, cl_n (":"));
  if (global && i->n > 1 && init && cl_strip (init)->k != E_INIT && !cl_bare_string (init)) {
    struct node *h = cl_nl (":", i);
    i = cl_l ();
    cl_push (i, h);
  }
  /* (a global's item that is sizeof or alignof of a type goes in a :: ttpc takes a page item whose
     items have children other than a :'s, a cast's type ... for a function: _thread_db_sizeof_pthread;
     a struct's first item too, gnulib quotearg.c's slotvec0 = { sizeof slot0, slot0 }: findutils
     quoted names into its code; tests globsize-check, gsizeof-check) */
  if (global) {
    long k = 0;
    while (k < i->n) {
      struct node *x = i->v[k];
      if (x->count && (cl_is (x, "sizeof") || cl_is (x, "alignof"))) { struct cl_list *w = cl_l (); cl_push (w, x); i->v[k] = cl_nl (":", w); }
      k++;
    }
  }
  if (cl_textj (j) && i->n && (!i->v[0]->count || cl_is (i->v[0], "content") || cl_is (i->v[0], "address")) && !cl_bare_string (init)) {
    struct node *h = cl_nl (":", i);
    i = cl_l ();
    cl_push (i, h);
  }
  /* (C++, batch 3: under char, u8 or i8 a leaf that names no local is text to ttpc: a member's bare name, char o = fill_;,
     goes in a :) */
  else if (T->cxx && (cl_eq (j, "char") || cl_eq (j, "u8") || cl_eq (j, "i8")) && i->n == 1 && !i->v[0]->count && i->v[0]->len
           && ((i->v[0]->text[0] >= 'a' && i->v[0]->text[0] <= 'z') || (i->v[0]->text[0] >= 'A' && i->v[0]->text[0] <= 'Z') || i->v[0]->text[0] == '_')) {
    struct node *h = cl_nl (":", i);
    i = cl_l ();
    cl_push (i, h);
  }
  C->in_global = saved;
  if (v->sp) {
    struct node *alnv = cl_align_node (v->sp->hasaln, v->sp->alnmax);
    if (alnv) cl_push (tls, alnv);
    if (!global && v->sp->cleanup) {
      char *g = cl_own (v->sp->cleanup);
      cl_want (g);
      cl_push (tls, cl_n1 ("cleanup", cl_n (cl_ffname (g))));
    }
    if (global && v->sp->section && cl_section_name_ok (v->sp->section)) { cl_push (tls, cl_n ("section")); cl_push (tls, cl_n (v->sp->section)); }
  }
  if (global && v->tls) cl_push (tls, cl_n ("thread local"));
  /* (F-34 (A), L1: a C static global, a function's static too, static first under its name, before constexpr) */
  if (global && !T->cxx && v->sc == SC_STATIC) cl_push (all, cl_n ("static"));
  /* (C++, Q17: constexpr first under the name (3b); a local written with auto has the word auto for its type run (1b)) */
  if (v->cexpr) cl_push (all, cl_n ("constexpr"));
  if (v->cxauto) {
    /* (Q17's follow-ups: auto under *, & or &&, its words in the order of before (address auto: auto / * pointer); auto
       a word of a type run then, as a C++ program only has it) */
    long q = v->cxak;
    t = cl_l ();
    if (q) cl_make (&C->word, "auto")->num = 1;
    while (q > 0) { q--; cl_push (t, cl_n (v->cxaw[q] == 1 ? "address" : v->cxaw[q] == 2 ? C->w_lref : C->w_rref)); }
    cl_push (t, cl_n ("auto"));
  }
  cl_append (all, tls);
  cl_append (all, t);
  cl_grouped (255 - all->n, i, all);
  return cl_nl (cl_cat (nm, ":"), all);
}

static void cl_place (long off, char **file, long *line, int *found)
{
  long lo = 0, hi = T->nmk - 1, m = -1, i, nline;
  *found = 0;
  if (off <= 0) return;
  off = off - 1;
  while (lo <= hi) { long mid = (lo + hi) / 2; if (T->mk[mid].off <= off) { m = mid; lo = mid + 1; } else hi = mid - 1; }
  if (m < 0) return;
  nline = T->mk[m].line;
  i = T->mk[m].off;
  while (i < off) { if (T->src[i] == '\n') nline++; i++; }
  {

    struct cs_buf b;
    long k = 0;
    cs_b_init (&b);
    while (k < T->mk[m].fl) {
      if (T->mk[m].f[k] == '\\' && k + 1 < T->mk[m].fl) k++;
      cs_b_byte (&b, T->mk[m].f[k]);
      k++;
    }
    *file = cl_copy (b.p, b.n);
  }
  *line = nline;
  *found = 1;
}
static void cl_line_at (long off, struct cl_list *o)
{
  char *f;
  long ln;
  int found;
  cl_place (off, &f, &ln, &found);
  if (!found || cstrlen (f) > 255) return;
  if (C->lfile && cl_eq (f, C->lfile) && ln == C->lline) return;
  {
    struct node *l = cl_n ("line");
    if (!C->lfile || !cl_eq (f, C->lfile)) nd_add (l, cl_n (f));
    nd_add (l, cl_num_node (ln));
    cl_push (o, l);
  }
  C->lfile = f;
  C->lline = ln;
}
static void cl_lstmt (struct cs_st *n, struct cl_list *o)
{
  cl_line_at (n->off, o);
  cl_stmt (n, o);
}
static void cl_body (struct cs_st *cs, struct cl_list *o)
{
  long i = 0;
  while (i < cs->nk) { cl_lstmt (cs->kid[i], o); i++; }
}
static void cl_sub_body (struct cs_st *s, struct cl_list *o) { if (s->k == S_BLOCK) cl_body (s, o); else cl_lstmt (s, o); }
static int cl_returns_twice (struct cs_ex *e)
{
  struct cs_ex *c, *f;
  char *nm;
  if (!e) return 0;
  c = cl_strip (e);
  if (c->k != E_CALL) return 0;
  f = cl_strip (cl_k (c, 0));
  if (f->k != E_REF) return 0;
  nm = cl_dn (f->d);
  return cl_eq (nm, "setjmp") || cl_eq (nm, "_setjmp") || cl_eq (nm, "__sigsetjmp") || cl_eq (nm, "sigsetjmp") || cl_eq (nm, "__builtin_setjmp") || cl_eq (nm, "getcontext") || cl_eq (nm, "_getcontext") || cl_eq (nm, "__getcontext") || cl_eq (nm, "vfork") || cl_eq (nm, "__vfork");
}
static void cl_effect (struct cs_ex *n, struct cl_list *o)
{
  struct cs_ex *s = cl_strip (n);
  if (s->k == E_UN && (cl_name_is (s, "++") || cl_name_is (s, "--") || cl_name_is (s, "post++") || cl_name_is (s, "post--"))) {
    cl_push (o, cl_atom (cl_k (s, 0)));
    cl_push (o, cl_n (cs_pick (cl_name_is (s, "++") || cl_name_is (s, "post++"), "++", "--")));
    return;
  }
  if (s->k == E_BIN && cl_name_is (s, "=") && cl_returns_twice (cl_k (s, 1))) {
    struct cs_ex *l = cl_k (s, 0), *r = cl_k (s, 1);
    struct cl_list *d = cl_ct (r->t), *x = cl_l ();
    cl_itemx (r, d);
    cl_push (x, cl_nl ("returns twice:", d));
    cl_expr (l, x);
    cl_push (x, cl_n ("="));
    cl_push (x, cl_n ("returns twice"));
    cl_push (o, cl_nl (":", x));
    return;
  }
  if (s->k == E_BIN && cl_name_is (s, ",")) {
    struct cl_list *x = cl_l ();
    cl_effect (cl_k (s, 0), x);
    cl_effect (cl_k (s, 1), x);
    cl_push (o, cl_nl (":", x));
    return;
  }
  cl_itemx (n, o);
}
static void cl_labelled (struct cs_st *n, struct cl_list *o);
/* (a switch whose cases stand inside its other statements, Duff's device: liblzma's lzma_decode,
   switch (coder->sequence) while (true) { ... case SEQ_IS_MATCH: ... }: a switch of gotos, each case
   to a label where the case stands, the default (or past the switch) its own; the statements as they
   are, each case a label, a break of the switch itself (not of a loop or a switch inside it) a goto
   past it) */
static struct cl_map *cl_duff_lab;
static char *cl_duff_end;
static int cl_duff_depth;
static long cl_duff_count;
static void cl_duff_find (struct cs_st *s, struct cl_list *cases)
{
  long i = 0;
  if (!s) return;
  if (s->k == S_SWITCH) return;
  if (s->k == S_CASE || s->k == S_DEFAULT) { cl_push (cases, (struct node *) s); cl_duff_find (s->a, cases); return; }
  if (s->k == S_BLOCK) { while (i < s->nk) { cl_duff_find (s->kid[i], cases); i++; } return; }
  if (s->k == S_IF) { cl_duff_find (s->a, cases); cl_duff_find (s->b, cases); return; }
  if (s->k == S_WHILE || s->k == S_DO || s->k == S_LABEL) { cl_duff_find (s->a, cases); return; }
  if (s->k == S_FOR) { cl_duff_find (s->b, cases); return; }
}
static char *cl_st_key (struct cs_st *s) { return cl_num ((long) s); }
/* whether a switch's body is not C's plain one: a case inside another statement, or a statement
   before the first case that is more than a declaration without a value */
static int cl_duff_is (struct cs_st *b)
{
  struct cl_list *cases = cl_l ();
  struct cl_map top;
  long i = 0, count = 1, seen = 0;
  struct cs_st **v = &b;
  top.tab = 0; top.count = 0;
  if (b->k == S_BLOCK) { v = b->kid; count = b->nk; }
  while (i < count) {
    struct cs_st *s = v[i];
    if (s->k == S_CASE || s->k == S_DEFAULT) {
      seen = 1;
      while (s && (s->k == S_CASE || s->k == S_DEFAULT)) { cl_set (&top, cl_st_key (s)); s = s->a; }
    } else if (!seen) {
      struct cs_dl *d = s->dl;
      if (s->k != S_DECL) return 1;
      while (d) { if (d->d && d->d->init) return 1; d = d->nxt; }
    }
    i++;
  }
  cl_duff_find (b, cases);
  i = 0;
  while (i < cases->n) { if (!cl_val (&top, cl_st_key ((struct cs_st *) cases->v[i]))) return 1; i++; }
  return 0;
}
static void cl_duff (struct cs_st *n, struct cl_list *o)
{
  struct cl_list *x = cl_l (), *cases = cl_l ();
  struct cl_map *lab = alloc (sizeof (struct cl_map)), *plab = cl_duff_lab;
  char *pend = cl_duff_end, *end, *base;
  int pdepth = cl_duff_depth, hasdef = 0;
  long i = 0;
  lab->tab = 0; lab->count = 0;
  cl_duff_count++;
  base = cl_cat ("switch ", cl_num (cl_duff_count));
  end = cl_label_name ((unsigned char *) cl_cat (base, " end"), cstrlen (base) + 4);
  cl_duff_find (n->a, cases);
  cl_itemx (cl_p (n->e), x);
  while (i < cases->n) {
    struct cs_st *c = (struct cs_st *) cases->v[i];
    char *nm = cl_cat3 (base, " case ", cl_num (i));
    char *l = cl_label_name ((unsigned char *) nm, cstrlen (nm));
    struct node *h;
    cl_put (lab, cl_st_key (c), l);
    if (c->k != S_CASE) { h = cl_n ("default"); hasdef = 1; }
    else {
      struct cl_list *y = cl_l ();
      cl_itemx (cl_p (c->e), y);
      if (c->e2) { cl_push (y, cl_n ("...")); cl_itemx (cl_p (c->e2), y); }
      h = cl_nl ("case", y);
    }
    nd_add (h, cl_n1 ("goto", cl_n (l)));
    cl_push (x, h);
    i++;
  }
  if (!hasdef) { struct node *h = cl_n ("default"); nd_add (h, cl_n1 ("goto", cl_n (end))); cl_push (x, h); }
  cl_push (o, cl_nl ("switch", x));
  cl_duff_lab = lab;
  cl_duff_end = end;
  cl_duff_depth = 0;
  /* (a block of statements in a group of its own, its declarations its own) */
  if (n->a->k == S_BLOCK) { struct cl_list *y = cl_l (); cl_body (n->a, y); cl_push (o, cl_nl (":", y)); }
  else cl_lstmt (n->a, o);
  cl_duff_lab = plab;
  cl_duff_end = pend;
  cl_duff_depth = pdepth;
  cl_push (o, cl_n (cl_cat (end, ":")));
}
static void cl_cases (struct cs_st *b, struct cl_list *o)
{
  struct cl_list *ou = cl_l ();
  long i = 0, count = 1;
  struct cs_st **v = &b;
  if (b->k == S_BLOCK) { v = b->kid; count = b->nk; }
  while (i < count) {
    struct cs_st *s = v[i];
    if (s->k == S_CASE || s->k == S_DEFAULT) cl_labelled (s, ou);
    else if (!ou->n) {
      struct cs_dl *d = s->dl;
      if (s->k != S_DECL) cl_fail ("a statement before the first case", 0);
      while (d) { if (d->d && d->d->init) cl_fail ("a statement before the first case", 0); d = d->nxt; }
      cl_stmt (s, o);
    } else {
      struct cl_list *x = cl_l ();
      cl_lstmt (s, x);
      cl_add_all (ou->v[ou->n - 1], x);
    }
    i++;
  }
  cl_append (o, ou);
}
static void cl_labelled (struct cs_st *n, struct cl_list *o)
{
  struct node *h;
  if (n->k != S_CASE) h = cl_n ("default");
  else {
    struct cl_list *x = cl_l ();
    cl_itemx (cl_p (n->e), x);
    if (n->e2) { cl_push (x, cl_n ("...")); cl_itemx (cl_p (n->e2), x); }
    h = cl_nl ("case", x);
  }
  cl_push (o, h);
  if (n->a && (n->a->k == S_CASE || n->a->k == S_DEFAULT)) { cl_labelled (n->a, o); return; }
  if (n->a) { struct cl_list *x = cl_l (); cl_lstmt (n->a, x); cl_add_all (h, x); }
}
static void cl_ifs (char *word, struct cs_st *n, struct cl_list *o)
{
  struct cl_list *x = cl_l ();
  cl_testx (cl_p (n->e), x);
  cl_sub_body (n->a, x);
  cl_push (o, cl_nl (word, x));
  if (n->b) {
    if (n->b->k == S_IF) cl_ifs ("else if", n->b, o);
    else { struct cl_list *y = cl_l (); cl_sub_body (n->b, y); cl_push (o, cl_nl ("else", y)); }
  }
}
static void cl_static_assert (struct cs_dl *d, struct cl_list *o)
{
  char *text = "";
  if (d->msg) {
    struct cl_bytes b;
    long long *el;
    long ne;
    cl_str_walk (d->msg, &b, &el, &ne);
    if (b.n == 0) text = "";
    else {
      if (!cl_pieces (b.p, b.n, 0)) cl_fail ("a text that is not UTF-8 text", 0);
      text = cl_copy (b.p, b.n);
    }
  }
  cl_push (o, cl_n1 ("comment", cl_n (cl_cat ("_Static_assert, checked by clang: ", text))));
}
static void cl_asm_stmt (struct cs_st *n, struct cl_list *o);
/* (whether csema writes a complex value as a : of temporaries and the result, cl_cx_bin's and
   cl_cx_conv's: a local of a struct type takes a : after it as its items, so such a value is assigned
   after the declaration instead) */
static int cl_cx_group (struct cs_ex *e)
{
  while (e->k == E_PAREN) e = cl_k (e, 0);
  if (!cl_cx_is (e->t)) return 0;
  if (e->k == E_BIN || e->k == E_CASS || e->k == E_STMTX) return 1;
  if (e->k == E_UN && cl_name_is (e, "-")) return 1;
  if ((e->k == E_ICE || e->k == E_CAST) && (e->op == CK_FLOATINGREALTOCOMPLEX || e->op == CK_INTEGRALREALTOCOMPLEX || e->op == CK_FLOATINGCOMPLEXCAST)) return 1;
  return 0;
}
/* (a local of a struct, union or complex type takes a lone : after it, or several items, as its items: an
   initializer that would be written so, a statement expression, ?:, a comma in parentheses or complex
   arithmetic (cl_cx_group), is assigned after the declaration instead; parentheses around another one are
   dropped, a copy either way: glibc's math_check_force_underflow_complex, __typeof (x) tmp = (x), read the
   copy's first part from x) */
/* (a call csema writes as the body of an always_inline wrapper, a : of its value: emmintrin.h's _mm_loadu_si128) */
static int cl_inlined_call (struct cs_ex *e)
{
  struct cs_ex *c;
  struct cs_decl *fd;
  while ((e->k == E_PAREN || e->k == E_ICE) && e->nk) e = e->kid[0];
  if (e->k != E_CALL || !e->nk) return 0;
  c = cl_strip (e->kid[0]);
  if (c->k != E_REF || !c->d || c->d->k != DK_FUNC || !cl_get (&C->ainlown, cl_own (cl_dn (c->d)))) return 0;
  fd = cl_get (&C->fn, cl_own (cl_dn (c->d)));
  return fd && cl_only_return (fd) != 0;
}
static int cl_agg_split (struct cs_decl *d)
{
  struct cs_ex *e, *x;
  int k = cs_kind (d->t);
  /* (a vector's too: xz's dict_repeat on x86_64, const __m128i x0 = _mm_loadu_si128 (p), its value a lone : that
     ttpc took as x0's items: the copy's bytes the address's) */
  if (k != TY_STRUCT && k != TY_UNION && k != TY_COMPLEX && k != TY_VECTOR) return 0;
  if (cl_inlined_call (d->init)) return 1;
  /* (the value under its conversions and parentheses: the kids as they are, a paren count or an E_PAREN; cl_k
     would make a count an E_PAREN) */
  e = d->init;
  while ((e->k == E_PAREN || e->k == E_ICE) && e->nk) e = e->kid[0];
  if (e->k == E_INIT || e->k == E_CLIT) return 0;
  if (e->k == E_STMTX || e->k == E_COND || e->k == E_BCOND || (e->k == E_BIN && cl_name_is (e, ",")) || cl_cx_group (d->init)) return 1;
  /* (else no parentheses, which a : would write: a copy of the value) */
  while (d->init->k == E_PAREN && d->init->nk) d->init = d->init->kid[0];
  for (x = d->init; x; ) {
    x->paren = 0;
    if (x->k != E_ICE || !x->nk) break;
    while (x->kid[0]->k == E_PAREN && x->kid[0]->nk) x->kid[0] = x->kid[0]->kid[0];
    x = x->kid[0];
  }
  return 0;
}
/* (F-37: a local's declaration, its items' temporaries (cl_iv_temp) before it) */
static void cl_iv_decl (struct cs_decl *d, struct cl_list *o)
{
  struct cl_list *ivo = cl_iv_out, *t = cl_l ();
  struct cs_ex *top = cl_iv_top, **set = cl_iv_set;
  long n = cl_iv_n;
  struct node *dn;
  cl_iv_mark (d->init);
  cl_iv_out = t;
  dn = cl_decl (d, 0, 0);
  cl_iv_out = ivo; cl_iv_top = top; cl_iv_set = set; cl_iv_n = n;
  cl_append (o, t);
  if (dn) cl_push (o, dn);
}
static void cl_decl_stmt (struct cs_st *n, struct cl_list *o)
{
  struct cs_dl *x = n->dl;
  while (x) {
    struct cs_decl *d = x->d;
    /* (C++, Q17's 2a: a static_assert leaves nothing, csema checked it) */
    if (x->kind == 1 && T->cxx) ;
    else if (x->kind == 1) cl_static_assert (x, o);
    else if (x->kind == 2) cl_set (&C->typedefs, cl_dn (d));
    else if (d->sc == SC_EXTERN) {
      if (d->sp && d->sp->err) d->errfn = 1;
      else {
        if (d->sp && d->sp->weak) cl_put_new (&C->weak, cl_dn (d), d);
        cl_want (cl_dn (d));
      }
    } else if (d->k == DK_FUNC) cl_fail ("a declaration of a function in a block, not extern", cl_dn (d));
    else if (d->sc == SC_STATIC && !cl_holds_addrlabel (d->init)) {
      /* (a later one of its name is that name and its number: e_acosh's cl) */
      char *g = cl_cat3 (cl_ffname (C->cur_fn), " ", cl_ffname (cl_dn (d)));
      long k = (long) cl_get (&C->staticcount, cl_dn (d)) + 1;
      cl_put (&C->staticcount, cl_dn (d), (char *) k);
      if (k > 1) g = cl_cat3 (g, " ", cl_num (k));
      d->global = g;
      /* (F-37: its compound literals statics too, g literal N, as a file scope global's: written in place they were the
         struct's items, (struct S) { 7, (v2) { 8, 9 }, 10 }'s vector ttpc: unknown name: v) */
      {
        char *cg = C->cur_global;
        int hg = C->has_cur_global;
        C->cur_global = g;
        C->has_cur_global = 1;
        cl_out (cl_decl (d, 1, g));
        C->cur_global = cg;
        C->has_cur_global = hg;
      }
    } else if (d->init && cl_agg_split (d)) {
      struct cs_ex *v = d->init;
      d->init = 0;
      if (!o->n && cl_eq (cl_lname (cl_dn (d)), "header")) d->hdrq = 1;
      cl_push (o, cl_decl (d, 0, 0));
      d->init = v;
      cl_push (o, cl_n (cl_dlname (d, cl_dn (d))));
      cl_push (o, cl_n ("="));
      cl_itemx (cl_p (v), o);
    } else {
      if (!o->n && cl_eq (cl_lname (cl_dn (d)), "header")) d->hdrq = 1;
      cl_iv_decl (d, o);
    }
    x = x->nxt;
  }
}
static void cl_clause_expr (struct cs_ex *e, int eff, struct cl_list *o)
{
  if (!e) { cl_push (o, cl_n (":")); return; }
  e = cl_p (e);
  if (eff) cl_effect (e, o); else cl_testx (e, o);
}
static void cl_stmt1 (struct cs_st *n, struct cl_list *o);
/* (a loop's or a switch's statements: a break there is its own, not a Duff switch's around it) */
static void cl_stmt (struct cs_st *n, struct cl_list *o)
{
  int loop = n->k == S_WHILE || n->k == S_DO || n->k == S_FOR || n->k == S_SWITCH;
  if (loop) cl_duff_depth++;
  cl_stmt1 (n, o);
  if (loop) cl_duff_depth--;
}
static void cl_stmt1 (struct cs_st *n, struct cl_list *o)
{
  switch (n->k) {
  case S_BLOCK: {
    struct cl_list *b = cl_l ();
    cl_body (n, b);
    if (b->n > 255) {
      struct cl_list *c = cl_l ();
      long i = 0;
      while (i < b->n) { if (!(cl_is (b->v[i], "line") && b->v[i]->count)) cl_push (c, b->v[i]); i++; }
      b = c;
      C->lfile = 0;
    }
    cl_push (o, cl_nl (":", b));
    return;
  }
  case S_DECL: cl_decl_stmt (n, o); return;
  case S_RETURN: {
    struct cl_list *x = cl_l ();
    if (n->e) cl_itemx (cl_p (n->e), x);
    cl_push (o, cl_nl ("return", x));
    return;
  }
  case S_ASM: cl_asm_stmt (n, o); return;
  case S_IF: cl_ifs ("if", n, o); return;
  case S_WHILE: {
    struct cl_list *x = cl_l ();
    cl_testx (cl_p (n->e), x);
    cl_sub_body (n->a, x);
    cl_push (o, cl_nl ("while", x));
    return;
  }
  case S_DO: {
    struct cl_list *x = cl_l ();
    cl_testx (cl_p (n->e), x);
    cl_sub_body (n->a, x);
    cl_push (o, cl_nl ("do while", x));
    return;
  }
  case S_FOR: {
    struct cl_list *i = cl_l (), *x = cl_l ();
    int isdecl = n->a != 0;
    if (n->a) cl_stmt (n->a, i);
    else cl_clause_expr (n->e, 1, i);
    if (isdecl && i->n > 1) {
      cl_push (x, cl_n (":"));
      cl_clause_expr (n->e2, 0, x);
      cl_clause_expr (n->e3, 1, x);
      cl_sub_body (n->b, x);
      cl_push (i, cl_nl ("for", x));
      cl_push (o, cl_nl (":", i));
      return;
    }
    cl_append (x, i);
    cl_clause_expr (n->e2, 0, x);
    cl_clause_expr (n->e3, 1, x);
    cl_sub_body (n->b, x);
    cl_push (o, cl_nl ("for", x));
    return;
  }
  case S_SWITCH: {
    struct cl_list *x = cl_l ();
    if (cl_duff_is (n->a)) { cl_duff (n, o); return; }
    cl_itemx (cl_p (n->e), x);
    cl_cases (n->a, x);
    cl_push (o, cl_nl ("switch", x));
    return;
  }
  case S_CASE: case S_DEFAULT: {
    char *l = cl_duff_lab ? cl_get (cl_duff_lab, cl_st_key (n)) : 0;
    if (l) {
      struct cl_list *x = cl_l ();
      if (n->a) cl_stmt (n->a, x);
      cl_push (o, cl_nl (cl_cat (l, ":"), x));
      return;
    }
    cl_labelled (n, o);
    return;
  }
  case S_LABEL: {
    char *l = cl_cat (cl_label_of (n->name, n->nlen, n->lk), ":");
    if (n->a && n->a->k == S_DECL) { cl_push (o, cl_n (l)); cl_stmt (n->a, o); return; }
    {
      struct cl_list *x = cl_l ();
      if (n->a) cl_stmt (n->a, x);
      /* (a label whose first statement is a number, gnulib's lock_unlock as ((void) 0): an empty statement
         before it, or ttpc reads name: number as a declaration without its type) */
      if (x->n && !x->v[0]->count && x->v[0]->len && cl_digit (x->v[0]->text[0])) {
        struct cl_list *y = cl_l ();
        cl_push (y, cl_n (""));
        cl_append (y, x);
        x = y;
      }
      cl_push (o, cl_nl (l, x));
    }
    return;
  }
  case S_GOTO: cl_push (o, cl_n1 ("goto", cl_n (cl_label_of (n->name, n->nlen, n->lk)))); return;
  case S_IGOTO: cl_push (o, cl_n1 ("goto", cl_nl ("content", cl_ex (cl_p (n->e))))); return;
  case S_BREAK:
    if (cl_duff_end && !cl_duff_depth) { cl_push (o, cl_n1 ("goto", cl_n (cl_duff_end))); return; }
    cl_push (o, cl_n ("break"));
    return;
  case S_CONTINUE: cl_push (o, cl_n ("continue")); return;
  case S_NULL: return;
  case S_EXPR: cl_effect (cl_p (n->e), o); return;
  }
  cl_fail ("the statement of kind", cl_num (n->k));
}

static char *cl_reg_of_name (char *s)
{
  if (C->target == 2) { if (s[0] == '_' && s[1] == 'x' && s[2] >= '0' && s[2] <= '8' && !s[3]) return s + 1; return 0; }
  if (s[0] == '_' && s[1] == '_' && s[2] == 'a' && s[3] >= '0' && s[3] <= '7' && !s[4]) return s + 2;
  return 0;
}
static void cl_syscall_x86 (struct cs_st *cs, struct cl_list *o, int *found);
static void cl_syscall_arm (struct cs_st *cs, struct cl_list *o, int *found);
static void cl_syscall (struct cs_st *cs, struct cl_list *o, int *found)
{
  struct cs_st *inner = 0;
  struct cl_map reg, regof, locals;
  long i = 0;
  int hasasm = 0;
  char *nr, *ar;
  *found = 0;
  if (C->target == 1) { cl_syscall_x86 (cs, o, found); return; }
  if (C->target == 3) { cl_syscall_arm (cs, o, found); return; }
  nr = cs_pick (C->target == 2, "x8", "a7");
  ar = cs_pick (C->target == 2, "x", "a");
  reg.tab = 0; reg.count = 0;
  regof.tab = 0; regof.count = 0;
  locals.tab = 0; locals.count = 0;
  while (i < cs->nk) { if (cs->kid[i]->k == S_BLOCK) { inner = cs->kid[i]; break; } i++; }
  if (!inner) return;
  i = 0;
  while (i < inner->nk) { if (inner->kid[i]->k == S_ASM) hasasm = 1; i++; }
  if (!hasasm) return;
  i = 0;
  while (i < inner->nk) {
    struct cs_st *s = inner->kid[i];
    if (s->k == S_DECL) {
      struct cs_dl *x = s->dl;
      while (x) {
        struct cs_decl *v = x->d;
        if (x->kind == 0 && v && v->sp && v->sp->asmlabel) {
          char *r = cl_reg_of_name (cl_dn (v));
          if (r) {
            cl_put (&regof, cl_dn (v), r);
            if (v->init) cl_put (&reg, r, v->init);
          }
        }
        x = x->nxt;
      }
    }
    i++;
  }

  i = 0;
  while (i < inner->nk) {
    struct cs_st *s = inner->kid[i];
    if (s->k == S_EXPR && s->e->k == E_BIN && cl_name_is (s->e, "=")) {
      struct cs_ex *l = cl_strip (cl_k (s->e, 0));
      if (l->k == E_REF && cl_has (&regof, cl_dn (l->d))) cl_put_new (&reg, cl_get (&regof, cl_dn (l->d)), cl_k (s->e, 1));
    }
    i++;
  }
  if (!cl_has (&reg, nr)) return;

  {
    long pass = 0;
    while (pass < 2) {
      struct cs_st *b = cs;
      if (pass) b = inner;
      i = 0;
      while (i < b->nk) {
        struct cs_st *s = b->kid[i];
        if (s->k == S_DECL) {
          struct cs_dl *x = s->dl;
          while (x) {
            if (x->kind == 0 && x->d && x->d->init && x->d->k == DK_VAR && !cl_has (&regof, cl_dn (x->d))) cl_put (&locals, cl_dn (x->d), x->d->init);
            x = x->nxt;
          }
        }
        i++;
      }
      pass++;
    }
  }
  {
    struct cl_list *x = cl_l ();
    struct cs_ex *num = cl_p (cl_get (&reg, nr));
    long a = 0;
    cl_itemx (num, x);
    while (a <= 5) {
      struct cs_ex *e = cl_get (&reg, cl_cat (ar, cl_num (a)));
      struct cs_ex *s;
      if (!e) break;
      e = cl_p (e);
      s = cl_strip (e);
      if (s->k == E_REF && cl_has (&locals, cl_dn (s->d))) e = cl_p (cl_get (&locals, cl_dn (s->d)));
      cl_itemx (e, x);
      a++;
    }
    cl_push (o, cl_nl ("syscall", x));
    *found = 1;
  }
}

static struct node *cl_nw (char *s) { return cl_n (s); }

static char **cl_split_ws (char *s, long *count)
{
  long room = 16, n = 0, i = 0;
  char **v = alloc (room * sizeof (char *));
  while (s[i]) {
    long b;
    while (s[i] == ' ' || s[i] == '\t' || s[i] == ',' || s[i] == '\n') i++;
    if (!s[i]) break;
    b = i;
    while (s[i] && s[i] != ' ' && s[i] != '\t' && s[i] != ',' && s[i] != '\n') i++;
    if (n + 1 >= room) cl_fail ("an asm instruction of many operands", s);
    v[n] = cl_copy ((unsigned char *) s + b, i - b);
    n++;
  }
  *count = n;
  return v;
}
static char *cl_csr (char *c)
{
  if (cl_eq (c, "fflags")) return "1";
  if (cl_eq (c, "frm")) return "2";
  if (cl_eq (c, "fcsr")) return "3";
  if (cl_all_digits (c)) return c;
  cl_fail ("the CSR", c);
  return 0;
}
static char *cl_rm (char *m)
{
  if (cl_eq (m, "rne")) return "0";
  if (cl_eq (m, "rtz")) return "1";
  if (cl_eq (m, "rdn")) return "2";
  if (cl_eq (m, "rup")) return "3";
  if (cl_eq (m, "rmm")) return "4";
  if (cl_eq (m, "dyn")) return "7";
  cl_fail ("the rounding mode", m);
  return 0;
}
static struct node *cl_ins (char *op, char *a0, char *a1, char *a2)
{
  struct node *n = cl_n (op);
  nd_add (n, cl_n (a0));
  nd_add (n, cl_n (a1));
  if (a2) nd_add (n, cl_n (a2));
  return n;
}
static char *cl_mem_base (char *m)
{
  long i = 0, v = 0;
  char *b;
  if (m[i] == '-') i++;
  while (cl_digit (m[i])) { v = v * 10 + (m[i] - '0'); i++; }
  if (m[i] != '(' || v) cl_fail ("the asm memory operand", m);
  b = cl_copy ((unsigned char *) m + i + 1, cstrlen (m) - i - 1);
  if (!b[0] || !cl_ends (b, ")")) cl_fail ("the asm memory operand", m);
  b[cstrlen (b) - 1] = 0;
  return b;
}
static long long cl_parse_num (char *s)
{
  long long v = 0;
  long i = 0;
  if (s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) {
    i = 2;
    while (s[i]) { v = v * 16 + cs_digitv (s[i]); i++; }
    return v;
  }
  if (s[0] == '0' && s[1]) { i = 1; while (s[i]) { v = v * 8 + (s[i] - '0'); i++; } return v; }
  while (s[i]) { v = v * 10 + (s[i] - '0'); i++; }
  return v;
}
static char *cl_xreg[] = { "zero", "ra", "sp", "gp", "tp", "t0", "t1", "t2", "s0", "s1", "a0", "a1", "a2", "a3", "a4", "a5", "a6", "a7", "s2", "s3", "s4", "s5", "s6", "s7", "s8", "s9", "s10", "s11", "t3", "t4", "t5", "t6" };
static void cl_asm_ins (char *line, struct cl_list *o)
{
  long na;
  char **v = cl_split_ws (line, &na), *op = v[0];
  char **a = v + 1;
  na = na - 1;
  if (cl_eq (op, "frrm") && na == 1) { cl_push (o, cl_ins ("csrrs", "2", "zero", a[0])); return; }
  if (cl_eq (op, "fsrm") && na == 1) { cl_push (o, cl_ins ("csrrw", "2", a[0], "zero")); return; }
  if (cl_eq (op, "frflags") && na == 1) { cl_push (o, cl_ins ("csrrs", "1", "zero", a[0])); return; }
  if (cl_eq (op, "fsflags") && na == 1) { cl_push (o, cl_ins ("csrrw", "1", a[0], "zero")); return; }
  if (cl_eq (op, "csrr") && na == 2) { cl_push (o, cl_ins ("csrrs", cl_csr (a[1]), "zero", a[0])); return; }
  if ((cl_eq (op, "csrw") || cl_eq (op, "csrs") || cl_eq (op, "csrc")) && na == 2) { cl_push (o, cl_ins (cl_cat ("csrr", op + 3), cl_csr (a[0]), a[1], "zero")); return; }
  if (cl_eq (op, "frsr") && na == 1) { cl_push (o, cl_ins ("csrrs", "3", "zero", a[0])); return; }
  if (cl_eq (op, "fssr") && na == 1) { cl_push (o, cl_ins ("csrrw", "3", a[0], "zero")); return; }
  if ((cl_eq (op, "csrrw") || cl_eq (op, "csrrs") || cl_eq (op, "csrrc")) && na == 3) {
    if (cl_all_digits (a[2])) cl_push (o, cl_ins (cl_cat (op, "i"), cl_csr (a[1]), a[2], a[0]));
    else cl_push (o, cl_ins (op, cl_csr (a[1]), a[2], a[0]));
    return;
  }
  if ((cl_eq (op, "fclass.s") || cl_eq (op, "fclass.d")) && na == 2) { struct node *n = cl_n (op); nd_add (n, cl_n (a[1])); nd_add (n, cl_n (a[0])); cl_push (o, n); return; }
  if ((cl_eq (op, "fmin.s") || cl_eq (op, "fmin.d") || cl_eq (op, "fmax.s") || cl_eq (op, "fmax.d")) && na == 3) { cl_push (o, cl_ins (op, a[2], a[1], a[0])); return; }
  if (cl_starts (op, "fcvt.") && (na == 2 || na == 3)) {

    char *r = op + 5;
    int ok = 0;
    if ((r[0] == 'w' || r[0] == 'l') && ((r[1] == '.' && (r[2] == 's' || r[2] == 'd') && !r[3]) || (r[1] == 'u' && r[2] == '.' && (r[3] == 's' || r[3] == 'd') && !r[4]))) ok = 1;
    if ((r[0] == 's' || r[0] == 'd') && r[1] == '.' && (r[2] == 'w' || r[2] == 'l') && (!r[3] || (r[3] == 'u' && !r[4]))) ok = 1;
    if (ok) {
      char *m = "7";
      if (na == 3) m = cl_rm (a[2]);
      cl_push (o, cl_ins (op, a[1], m, a[0]));
      return;
    }
  }

  {
    long dot = 0;
    while (op[dot] && op[dot] != '.') dot++;
    if (op[dot] == '.' && (op[dot + 1] == 'w' || op[dot + 1] == 'd') && (op[dot + 2] == 0 || op[dot + 2] == '.')) {
      char *ins = cl_copy ((unsigned char *) op, dot);
      char *bits = op + dot + 2;
      if (cl_eq (ins, "lr") || cl_eq (ins, "sc") || cl_eq (ins, "amoswap") || cl_eq (ins, "amoadd") || cl_eq (ins, "amoxor") || cl_eq (ins, "amoand") || cl_eq (ins, "amoor") || cl_eq (ins, "amomin") || cl_eq (ins, "amomax") || cl_eq (ins, "amominu") || cl_eq (ins, "amomaxu")) {
        char *name = cl_copy ((unsigned char *) op, dot + 2);
        int aq = 0, rl = 0;
        long i = 0;
        while (bits[i]) { if (bits[i] == 'q') aq = 1; if (bits[i] == 'r' && bits[i + 1] == 'l') rl = 1; i++; }
        if (cl_eq (ins, "lr") && na == 2) {
          struct node *n = cl_n (name);
          nd_add (n, cl_num_node (aq)); nd_add (n, cl_num_node (rl)); nd_add (n, cl_n (cl_mem_base (a[1]))); nd_add (n, cl_n (a[0]));
          cl_push (o, n);
          return;
        }
        if (na == 3) {
          struct node *n = cl_n (name);
          nd_add (n, cl_num_node (aq)); nd_add (n, cl_num_node (rl)); nd_add (n, cl_n (a[1])); nd_add (n, cl_n (cl_mem_base (a[2]))); nd_add (n, cl_n (a[0]));
          cl_push (o, n);
          return;
        }
      }
    }
  }
  if (cl_eq (op, ".insn") && na == 6 && cl_eq (a[0], "i") && (cl_eq (a[1], "0x0f") || cl_eq (a[1], "0x0F")) && cl_eq (a[2], "0") && cl_eq (a[3], "x0") && cl_eq (a[4], "x0")) {
    long long imm = cl_parse_num (a[5]) & 0xfff;
    struct node *n = cl_n ("fence");
    nd_add (n, cl_num_node (imm >> 8));
    nd_add (n, cl_num_node ((imm >> 4) & 15));
    nd_add (n, cl_num_node (imm & 15));
    cl_push (o, n);
    return;
  }
  if (cl_eq (op, ".insn") && na == 1 && cl_starts (a[0], "0x") && cstrlen (a[0]) == 10) {
    long long w = cl_parse_num (a[0]);
    if ((w & 0x707f) == 0x2073 && ((w >> 15) & 31) == 0) {
      char *rd = cl_xreg[(w >> 7) & 31];
      cl_push (o, cl_ins ("csrrs", cl_num (w >> 20), "zero", rd));
      if (C->asm_rd_out) { struct node *n = cl_n ("mv"); nd_add (n, cl_n (rd)); nd_add (n, cl_n ("t0")); cl_push (o, n); }
      return;
    }
  }
  cl_fail ("the asm instruction", line);
}
static long cl_size_class (char *t)
{
  if (cl_eq (t, "u64") || cl_eq (t, "long") || cl_eq (t, "i64")) return 8;
  if (cl_eq (t, "u32") || cl_eq (t, "int") || cl_eq (t, "i32")) return 4;
  return 0;
}

struct cl_asm { char *tmpl; char **oc, **ic; long noc, nic; int clob1; char **cl; long ncl; char **on, **inm; };
static char *cl_str_raw (struct node *s)
{

  struct cs_buf b;
  long i = 0, np = 1;
  cs_b_init (&b);
  if (cs_is (s, "str")) np = s->count;
  while (i < np) {
    struct node *k = s;
    struct cs_buf t;
    long at;
    if (cs_is (s, "str")) k = s->kids[i];
    cs_b_init (&t);
    cs_tok_bytes (k, &t);
    cs_lit_prefix (t.p, &at);
    cs_b_bytes (&b, t.p + at + 1, t.n - at - 2);
    i++;
  }
  return cl_copy (b.p, b.n);
}
static void cl_asm_parts (struct cs_st *n, struct cl_asm *r)
{
  struct node *a = n->src;
  long i = 0, sec = 0;
  r->tmpl = 0;
  r->noc = 0;
  r->nic = 0;
  r->clob1 = 0;
  r->ncl = 0;
  r->cl = alloc (64 * sizeof (char *));
  r->oc = alloc (64 * sizeof (char *));
  r->ic = alloc (64 * sizeof (char *));
  r->on = alloc (64 * sizeof (char *));
  r->inm = alloc (64 * sizeof (char *));
  while (i < a->count) {
    struct node *k = a->kids[i];
    if (!r->tmpl && (cs_is (k, "str") || (!k->count && k->len && k->text[0] == '"') || cs_is (k, "token"))) {

      char *raw = cl_str_raw (k);
      struct cs_buf b;
      long j = 0;
      cs_b_init (&b);
      while (raw[j]) {
        if (raw[j] == '\\' && raw[j + 1] == 't') { cs_b_byte (&b, ' '); j += 2; continue; }
        if (raw[j] == '\\' && raw[j + 1] == 'n') { cs_b_byte (&b, ';'); j += 2; continue; }
        if (raw[j] == '\\' && raw[j + 1]) { cs_b_byte (&b, raw[j]); cs_b_byte (&b, raw[j + 1]); j += 2; continue; }
        cs_b_byte (&b, raw[j]);
        j++;
      }
      r->tmpl = cl_copy (b.p, b.n);
    } else if (cs_is (k, ":")) {
      if (sec < 2) {
        long j = 0;
        while (j < k->count) {
          struct node *o = k->kids[j];
          if (cs_is (o, "operand")) {
            char *c = cl_str_raw (o->kids[o->count - 2]), *nm = 0;
            /* ([name]: %[name] in the template) */
            if (o->count >= 3 && cs_is (o->kids[0], "[]") && o->kids[0]->count) { struct node *t = o->kids[0]->kids[0]; nm = cl_copy (t->text, t->len); }
            if (sec == 0) { r->on[r->noc] = nm; r->oc[r->noc] = c; r->noc = r->noc + 1; } else { r->inm[r->nic] = nm; r->ic[r->nic] = c; r->nic = r->nic + 1; }
          }
          j++;
        }
      }
      else if (sec == 2) {
        long j = 0;
        while (j < k->count) {
          char *c = cl_str_raw (k->kids[j]);
          if (cl_eq (c, "st(1)")) r->clob1 = 1;
          if (r->ncl < 64) { r->cl[r->ncl] = c; r->ncl = r->ncl + 1; }
          j++;
        }
      }
      sec++;
    }
    i++;
  }
  if (!r->tmpl) r->tmpl = "";
}

static void cl_asm_ops (struct cs_st *n, struct cl_asm *p)
{
  long i = 0;
  struct cs_ex **ops = n->ops;
  cl_asm_parts (n, p);
  if (n->nops != p->noc + p->nic) cl_fail ("an asm statement whose operands are not its text's", 0);
  while (i < n->nops) { ops[i] = cl_p (ops[i]); i++; }
  i = 0;
  while (i < p->noc) {
    struct cs_ex *x = ops[i];
    if (x->k == E_CAST) {
      struct cs_ex *in = cl_strip (cl_k (x, 0));
      char *to = cl_tword_int (x), *from = cl_tword_int (in);
      if (cl_eq (to, from) || (cl_size_class (to) && cl_size_class (to) == cl_size_class (from))) ops[i] = in;
    }
    i++;
  }
}
static char *cl_constraint_clean (char *c)
{

  struct cs_buf b;
  long i = 0;
  cs_b_init (&b);
  while (c[i]) { if (c[i] != '=' && c[i] != '+' && c[i] != '&') cs_b_byte (&b, c[i]); i++; }
  return cl_copy (b.p, b.n);
}
static int cl_regs_only (char *k)
{
  long i = 0;
  if (!k[0]) return 0;
  /* (g, any general operand: a register, test-strcmp's asm ("" : "=g" (r) : "0" (r))) */
  while (k[i]) { if (k[i] != 'r' && k[i] != 'J' && k[i] != 'K' && k[i] != 'g') return 0; i++; }
  return 1;
}
static int cl_has_plus (char *c) { long i = 0; while (c[i]) { if (c[i] == '+') return 1; i++; } return 0; }
static void cl_name_clean (struct cs_buf *b, char *s)
{

  long i = 0;
  int run = 0;
  while (s[i]) {
    if (cl_digit (s[i]) || (s[i] >= 'a' && s[i] <= 'z') || (s[i] >= 'A' && s[i] <= 'Z')) { cs_b_byte (b, s[i]); run = 0; }
    else if (!run) { cs_b_byte (b, '_'); run = 1; }
    i++;
  }
}
static void cl_alnum (struct cs_buf *b, char *s)
{
  long i = 0;
  while (s[i]) { if (cl_digit (s[i]) || (s[i] >= 'a' && s[i] <= 'z') || (s[i] >= 'A' && s[i] <= 'Z')) cs_b_byte (b, s[i]); i++; }
}
static void cl_asm_other (struct cs_st *n, struct cl_list *o);
static void cl_asm_keep (struct cl_list *code);
static void cl_unshift1 (struct cl_list *l, struct node *n) { struct cl_list *one = cl_l (); cl_push (one, n); cl_unshift (l, one); }

static unsigned int cl_rol (unsigned int v, int b) { return (v << b) | (v >> (32 - b)); }
static char *cl_sha1_hex (unsigned char *m, long n)
{
  unsigned int h[5], w[80];
  long total = ((n + 8) / 64 + 1) * 64, i = 0;
  unsigned char *b = alloc (total + 1);
  char *r = alloc (41);
  h[0] = 0x67452301; h[1] = 0xEFCDAB89; h[2] = 0x98BADCFE; h[3] = 0x10325476; h[4] = 0xC3D2E1F0;
  while (i < n) { b[i] = m[i]; i++; }
  b[n] = 0x80;
  { long long bits = n * 8; long k = 0; while (k < 8) { b[total - 1 - k] = (bits >> (8 * k)) & 0xff; k++; } }
  i = 0;
  while (i < total) {
    unsigned int x0 = h[0], x1 = h[1], x2 = h[2], x3 = h[3], x4 = h[4];
    long t = 0;
    while (t < 16) { long at = i + 4 * t; w[t] = ((unsigned int) b[at] << 24) | ((unsigned int) b[at + 1] << 16) | ((unsigned int) b[at + 2] << 8) | b[at + 3]; t++; }
    while (t < 80) { w[t] = cl_rol (w[t - 3] ^ w[t - 8] ^ w[t - 14] ^ w[t - 16], 1); t++; }
    t = 0;
    while (t < 80) {
      unsigned int fv, kv, tmp;
      if (t < 20) { fv = (x1 & x2) | ((~x1) & x3); kv = 0x5A827999; }
      else if (t < 40) { fv = x1 ^ x2 ^ x3; kv = 0x6ED9EBA1; }
      else if (t < 60) { fv = (x1 & x2) | (x1 & x3) | (x2 & x3); kv = 0x8F1BBCDC; }
      else { fv = x1 ^ x2 ^ x3; kv = 0xCA62C1D6; }
      tmp = cl_rol (x0, 5) + fv + x4 + kv + w[t];
      x4 = x3; x3 = x2; x2 = cl_rol (x1, 30); x1 = x0; x0 = tmp;
      t++;
    }
    h[0] = h[0] + x0; h[1] = h[1] + x1; h[2] = h[2] + x2; h[3] = h[3] + x3; h[4] = h[4] + x4;
    i += 64;
  }
  i = 0;
  while (i < 20) {
    unsigned int v = (h[i / 4] >> (24 - 8 * (i % 4))) & 0xff;
    r[2 * i] = "0123456789abcdef"[v >> 4];
    r[2 * i + 1] = "0123456789abcdef"[v & 15];
    i++;
  }
  return r;
}
static char *cl_asm_sha_name (char *name, char *sig)
{
  char *h = cl_sha1_hex ((unsigned char *) sig, cstrlen (sig));
  char *nw = cl_cat3 (name, "_", cl_copy ((unsigned char *) h, 6));
  char *old = cl_get (&C->asmsig, nw);
  if (old && !cl_eq (old, sig)) cl_fail ("two asm statements of one name", nw);
  cl_put (&C->asmsig, nw, sig);
  return nw;
}
static void cl_asm_stmt (struct cs_st *n, struct cl_list *o)
{
  struct cl_asm p;
  long i = 0, nargs = 0, ni = 0, nf = 0, ret = -1, nops = n->nops;
  char *fret = 0;
  char **text = alloc ((nops + 1) * sizeof (char *));
  long *argop = alloc ((nops + 1) * sizeof (long));
  int *argaddr = alloc ((nops + 1) * sizeof (int)), *argplus = alloc ((nops + 1) * sizeof (int));
  char **argreg = alloc ((nops + 1) * sizeof (char *));
  struct cl_list *code = cl_l ();
  struct cs_ex **ops = n->ops;
  if (C->target != 0) { cl_asm_other (n, o); return; }
  cl_asm_ops (n, &p);
  i = 0;
  while (i < nops) {
    char *c = i < p.noc ? p.oc[i] : p.ic[i - p.noc];
    char *k = cl_constraint_clean (c);
    if (cl_eq (k, "f") && i < p.noc && !cl_has_plus (c)) {
      char *t = cl_tword (ops[i]);
      if (ret >= 0) cl_fail ("an asm statement with two register outputs", 0);
      ret = i;
      if (cl_eq (t, "float")) fret = "s"; else if (cl_eq (t, "double")) fret = "d"; else cl_fail ("an asm operand f of that type", 0);
      text[i] = "ft0";
    } else if (cl_eq (k, "f") && i >= p.noc) {
      char *t = cl_tword (ops[i]);
      if (!cl_eq (t, "float") && !cl_eq (t, "double")) cl_fail ("an asm operand f of that type", 0);
      argop[nargs] = i;
      argreg[nargs] = cl_cat ("fa", cl_num (nf));
      nf++;
      text[i] = argreg[nargs];
      nargs++;
    } else if (cl_eq (k, "i") && i >= p.noc) {
      long long v;
      if (!cl_int_const (ops[i], &v)) cl_fail ("an asm operand i that is no constant", 0);
      text[i] = cl_num (v);
    } else if (cl_regs_only (k) && i < p.noc) {
      if (ret >= 0) cl_fail ("an asm statement with two register outputs", 0);
      ret = i;
      text[i] = "t0";
      if (cl_has_plus (c)) {
        argop[nargs] = i;
        argplus[nargs] = 1;
        argreg[nargs] = cl_cat ("a", cl_num (ni));
        ni++;
        nargs++;
      }
    } else if (cl_regs_only (k)) {
      argop[nargs] = i;
      argreg[nargs] = cl_cat ("a", cl_num (ni));
      ni++;
      text[i] = argreg[nargs];
      nargs++;
    } else if (cl_digit (k[0]) && !k[1] && i >= p.noc && ret >= 0 && k[0] - '0' == ret) {
      argop[nargs] = i;
      argplus[nargs] = 1;
      argreg[nargs] = cl_cat ("a", cl_num (ni));
      ni++;
      nargs++;
      text[i] = "t0";
    } else if (cl_eq (k, "A") || cl_eq (k, "m")) {
      argop[nargs] = i;
      argaddr[nargs] = 1;
      argreg[nargs] = cl_cat ("a", cl_num (ni));
      ni++;
      if (cl_eq (k, "A")) text[i] = cl_cat3 ("(", argreg[nargs], ")"); else text[i] = cl_cat3 ("0(", argreg[nargs], ")");
      nargs++;
    } else cl_fail ("the asm constraint", c);
    i++;
  }
  {

    struct cs_buf b;
    char *t;
    long j = 0;
    cs_b_init (&b);
    while (p.tmpl[j]) {
      if (p.tmpl[j] == '%') {
        long m = j + 1, v = 0;
        if (p.tmpl[m] == 'z') m++;
        if (cl_digit (p.tmpl[m])) {
          while (cl_digit (p.tmpl[m])) { v = v * 10 + (p.tmpl[m] - '0'); m++; }
          if (v >= nops || !text[v]) cl_fail ("the asm operand", p.tmpl);
          cs_b_str (&b, text[v]);
          j = m;
          continue;
        }
      }
      cs_b_byte (&b, p.tmpl[j]);
      j++;
    }
    t = cl_copy (b.p, b.n);

    j = 0;
    while (j < nargs) {
      if (argplus[j]) { struct node *m = cl_n ("mv"); nd_add (m, cl_n (argreg[j])); nd_add (m, cl_n ("t0")); cl_push (code, m); }
      j++;
    }
    {
      int any = 0;
      long q = 0;
      while (p.tmpl[q]) { if (p.tmpl[q] == '%') any = 1; q++; }
      C->asm_rd_out = ret >= 0 && !any;
    }

    j = 0;
    while (t[j]) {
      long e = j, x;
      char *line;
      int blank = 1;
      while (t[e] && t[e] != ';') e++;
      line = cl_copy ((unsigned char *) t + j, e - j);
      x = 0;
      while (line[x]) { if (line[x] != ' ' && line[x] != '\t' && line[x] != '\n') blank = 0; x++; }
      if (!blank) cl_asm_ins (line, code);
      j = e;
      if (t[j] == ';') j++;
    }
    if (fret) { struct node *m = cl_n (cs_pick (fret[0] == 's', "fmv.x.w", "fmv.x.d")); nd_add (m, cl_n ("ft0")); nd_add (m, cl_n ("t0")); cl_push (code, m); }
    if (ret >= 0) { struct node *m = cl_n ("mv"); nd_add (m, cl_n ("t0")); nd_add (m, cl_n ("a0")); cl_push (code, m); }
  }
  {
    struct cs_buf nm, sg;
    char *name, *sig, *old;
    long j = 0;
    cs_b_init (&nm);
    cl_name_clean (&nm, cl_cat ("__asm_", p.tmpl));
    cs_b_byte (&nm, '_');
    while (j < p.noc) { cl_alnum (&nm, p.oc[j]); j++; }
    j = 0;
    while (j < p.nic) { cl_alnum (&nm, p.ic[j]); j++; }
    name = cl_copy (nm.p, nm.n);
    cs_b_init (&sg);
    cs_b_str (&sg, p.tmpl);
    cs_b_str (&sg, " : ");
    j = 0;
    while (j < p.noc) { if (j) cs_b_byte (&sg, ' '); cs_b_str (&sg, p.oc[j]); j++; }
    cs_b_str (&sg, " : ");
    j = 0;
    while (j < p.nic) { if (j) cs_b_byte (&sg, ' '); cs_b_str (&sg, p.ic[j]); j++; }
    sig = cl_copy (sg.p, sg.n);
    old = cl_get (&C->asmsig, name);
    if (old && !cl_eq (old, sig)) name = cl_asm_sha_name (name, sig);
    else cl_put (&C->asmsig, name, sig);
    if (!cl_val (&C->asmfn, name)) {
      struct cl_list *d = cl_l ();
      cl_set (&C->asmfn, name);
      /* (F-34 (A), L1: an asm statement's function, its folder's own: two csema runs do not know each other's signatures of one name) */
      if (!T->cxx) cl_push (d, cl_n ("static"));
      cl_push (d, cl_n ("asm"));
      cl_push (d, cl_n1 ("comment", cl_n (cl_cat3 ("glibc's asm statement \"", p.tmpl, "\""))));
      cl_asm_keep (code);
      cl_append (d, code);
      cl_push (d, cl_n ("ret"));
      cl_out (cl_nl (cl_cat (name, ":"), d));
    }
    {
      struct cl_list *args = cl_l ();
      struct node *cnode;
      j = 0;
      while (j < nargs) {
        if (argaddr[j]) cl_push (args, cl_n1 ("address", cl_atom (ops[argop[j]])));
        else cl_push (args, cl_atom (ops[argop[j]]));
        j++;
      }
      cnode = cl_nl (name, args);
      if (fret) {
        struct cl_list *t = cl_l (), *v = cl_l ();
        cl_w (t, "address");
        cl_w (t, cs_pick (fret[0] == 's', "u32", "u64"));
        cl_push (v, cl_n1 ("address", cl_atom (ops[ret])));
        cl_push (o, cl_n1 ("content", cl_cast_node (t, v)));
        cl_push (o, cl_n ("="));
        cl_push (o, cnode);
        return;
      }
      if (ret >= 0) {
        cl_itemx (ops[ret], o);
        cl_push (o, cl_n ("="));
        cl_push (o, cnode);
        return;
      }
      cl_push (o, cnode);
    }
  }
}

/* (M2 Q19: a constructor of a dynamic class stores its vptr: its vtable's functions, its bases' too, in the tree; and
   C++'s RTTI, Q23: a dynamic class with a type_info that no constructor reaches is written dynamic all the same,
   its vtable's functions wanted so, cl_want_vts) */
static void cl_want_vt (struct cs_rec *c)
{
  /* (M2 Q21: every base's, each class once on the way) */
  struct cs_rec *stk[64], *r;
  int ns = 0;
  stk[ns++] = c;
  while (ns) {
    long j = 0;
    int bk = 0;
    r = stk[--ns];
    while (j < r->nmeth) {
      struct cs_decl *m = r->meth[j++];
      /* (M2 Q20: a pure one without a body has none to want; its slot is __cxa_pure_virtual's, the C++ runtime's
         (csema's prelude); a virtual destructor's deleting one (ttpc's) calls the class's operator delete, its own
         or the global one) */
      if (m->mvirt && m->mkey && !m->mdel && !(m->mpure && !m->mdef)) cl_want_m (m);
      if (m->mvirt && m->mpure) {
        struct cs_decl *pv = cs_nlook ((unsigned char *) "__cxa_pure_virtual", 18, 0);
        if (!pv || pv->k != DK_FUNC) cl_fail ("no __cxa_pure_virtual (the C++ runtime's) for a pure virtual function", 0);
        cl_want (cl_own (cl_dn (pv)));
      }
      if (m->mvirt && m->mkind == 3) {
        struct cs_decl *od = r->ops[1] ? r->ops[1] : cx_global_op ("operator delete", 0);
        cl_want (cl_own (cl_dn (od)));
      }
    }
    while (bk < r->nbase && ns < 64) stk[ns++] = r->bases[bk++];
  }
}
static struct node *cl_function (char *name, struct cs_decl *d)
{
  struct cl_list *head = cl_l (), *ps = cl_l (), *st = cl_l ();
  struct cs_ty *f = cs_canon (d->t);
  long i = 0;
  C->staticcount.tab = 0;
  C->staticcount.count = 0;
  char *saved_fn = C->cur_fn;
  char *file, *comment;
  long nst = 0;
  struct cl_list **sts;
  C->cur_fn = name;
  /* (M2 Q19: a constructor of a dynamic class stores its vptr: its vtable's functions, its bases' too, in the tree) */
  if (d->cls && d->mkind == 2 && d->cls->dyn) cl_want_vt (d->cls);
  /* (C++: a constructor or destructor has no type run, Q2) */
  /* (C++, Q17's 1b: a result written auto is the word auto, ttpc finds its type from the returns; the type is still noted) */
  if (d->mkind < 2 && d->cxauto) { struct cl_list *unused = cl_l (); cl_ctype (f->to, unused); cl_push (head, cl_n ("auto")); }
  else if (d->mkind < 2) cl_ctype (f->to, head);
  cl_want_abi (f->to, 0);
  { long q = 0; while (q < d->np) { cl_want_abi (d->ps[q].t, 0); q++; } }
  while (i < d->np) {
    char *pn;
    struct cl_list *t;
    if (d->ps[i].name && d->ps[i].nlen) pn = cl_copy (d->ps[i].name, d->ps[i].nlen);
    else pn = cl_cat ("p", cl_num (i + 1));
    t = cl_ct (d->ps[i].t);
    /* (C++: a parameter's default, the word default and its value after the type run, documentation only: every call
       writes its arguments out; the user's (c) and q12b (1) of 2026-12-17) */
    if (cx_dflt_written (d, i)) { cl_push (t, cl_n ("default")); cl_itemx (cl_p (cx_dflt_written (d, i)), t); }
    cl_push (head, cl_nl (cl_cat (cl_lname (pn), ":"), t));
    i++;
  }
  if (f->var) cl_push (head, cl_n ("..."));
  file = C->ifile;
  comment = cl_cat3 (cl_unit_label (), " ", file);
  cl_push (head, cl_n1 ("comment", cl_n (comment)));
  if (d->sp && d->sp->ctor) {
    struct node *c = cl_n (cs_pick (d->sp->ctor == 1, "constructor", "destructor"));
    struct cl_list *h = cl_l ();
    if (d->sp->ctorprio >= 0) nd_add (c, cl_num_node (d->sp->ctorprio));
    cl_push (h, c);
    cl_append (h, head);
    head = h;
  }

  if (d->sp && d->sp->pcs) cl_unshift1 (head, cl_n ("base pcs"));
  /* (F-21) code for AVX, AVX-512 on x86_64: its vectors of 32 (64) bytes in ymm (zmm) registers, ttpc's avx (avx512) */
  if (d->sp && d->sp->avx && T->target == 1) cl_unshift1 (head, cl_n (cs_pick (d->sp->avx == 2, "avx512", "avx")));
  C->lfile = 0;
  C->lline = 0;

  sts = alloc ((d->body->nk + 2) * sizeof (struct cl_list *));
  {
    struct cl_list *at = cl_l ();
    cl_line_at (d->off, at);
    if (at->n) { sts[nst] = at; nst++; }
  }
  i = 0;
  while (i < d->body->nk) { struct cl_list *x = cl_l (); cl_lstmt (d->body->kid[i], x); sts[nst] = x; nst++; i++; }
  /* (main's end is a return of 0, C99's 5.1.2.2.3, where its last statement is no return: elf's
     tst-initorder, tst-nodeps1, tst-unwind-ctor exited with what the last call left in the result's register) */
  if (cl_eq (name, "main") && cs_canon (f->to)->k == TY_INT && (!d->body->nk || d->body->kid[d->body->nk - 1]->k != S_RETURN)) {
    struct cl_list *x = cl_l (), *r = cl_l ();
    cl_push (r, cl_num_node (0));
    cl_push (x, cl_nl ("return", r));
    sts[nst] = x;
    nst++;
  }
  {
    long total = 0;
    i = 0;
    while (i < nst) { total = total + sts[i]->n; i++; }
    if (head->n + total <= 255) {
      i = 0;
      while (i < nst) { cl_append (st, sts[i]); i++; }
    } else {
      struct cl_list *cur = cl_l ();
      long layers = 0;
      i = 0;
      while (i < nst) {
        if (cur->n + sts[i]->n > 255) {
          cl_push (st, cl_nl (cl_cat (cl_num (layers), ":"), cur));
          layers++;
          cur = cl_l ();
        }
        cl_append (cur, sts[i]);
        i++;
      }
      if (cur->n) { cl_push (st, cl_nl (cl_cat (cl_num (layers), ":"), cur)); layers++; }
      if (head->n + layers > 255) cl_fail ("a function too long for layers of one level", 0);
    }
  }
  C->cur_fn = saved_fn;
  /* (F-34 (A), L1, the user's choice of 2026-12-29: a C static function, static first under its name; ttpc takes every
     function or global without it as one with linkage, one in a program of two library folders, the first include's) */
  /* (and a gnu89/gnu_inline extern inline body that no unit of the run defines plainly (it would be the one in C->fn):
     C gives it no symbol, it is its unit's; two folders may have two bodies of the name, a port's helper, another gcc's
     intrinsics: F-34 (A), L1) */
  if (!T->cxx && !d->cls && (d->sc == SC_STATIC || cl_extern_inline (d))) cl_push (ps, cl_n ("static"));
  /* (C++: a method under its struct by its own name, explicit first (Q7's 3a), then const) */
  /* (a member C++ makes, implicit, or one = default, default: first, Q8's 2a, 3) */
  /* (a static method, static first: Q13 (b), as const) */
  /* (Q15 (b): a member that is not public, private or protected first, before static) */
  /* (M2 Q19 (a): virtual first, on an override too) */
  if (d->cls && d->mvirt) cl_push (ps, cl_n ("virtual"));
  /* (M2 Q20 (a): pure after virtual, its body kept) */
  if (d->cls && d->mpure) cl_push (ps, cl_n ("pure"));
  if (d->cls && d->macc) cl_push (ps, cl_n (d->macc == 1 ? "protected" : "private"));
  if (d->cls && d->mstatic) cl_push (ps, cl_n ("static"));
  /* (Q17's 3b: constexpr, after static) */
  if (d->cexpr) cl_push (ps, cl_n ("constexpr"));
  if (d->cls && d->mimpl) cl_push (ps, cl_n (d->mimpl == 2 ? "default" : "implicit"));
  if (d->cls && d->mexpl) cl_push (ps, cl_n ("explicit"));
  if (d->cls && d->mconst) cl_push (ps, cl_n ("const"));
  cl_append (ps, head);
  cl_append (ps, st);
  if (d->cls) return cl_nl (cl_cat (cl_vmeth (d), ":"), ps);
  return cl_nl (cl_cat (cl_ffname (name), ":"), ps);
}
