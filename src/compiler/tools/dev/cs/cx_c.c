/* Copyright (C) 2026 Nico Verrijdt
   This file is part of ttp. It is free software: you can redistribute it
   and/or modify it under the terms of the GNU General Public License as
   published by the Free Software Foundation, version 3 of the License.
   It comes with no warranty. See the file LICENSE for the full text.  */

/* cx_c.c (in cs.c): C++'s classes (lane A-cxx, M1), as the user chose them: a method is a child of its
   struct, its body there (also one defined outside its class, S::get), a member named alone inside a
   method is this object's, a method is called as a path (s / get / .) (Q1, 2026-12-05) */
static int cx_via_vbase (struct cs_rec *d, struct cs_rec *b);   /* (Q22, batch 3) */
static int cx_derives (struct cs_rec *d, struct cs_rec *b);   /* (new of a copy, batch 4) */

static void cx_add_meth (struct cs_rec *r, struct cs_decl *d)
{
  if (r->nmeth == r->roommeth) {
    long m = r->roommeth * 2 + 8, i = 0;
    struct cs_decl **a = alloc (m * sizeof (struct cs_decl *));
    while (i < r->nmeth) { a[i] = r->meth[i]; i++; }
    r->meth = a;
    r->roommeth = m;
  }
  r->meth[r->nmeth++] = d;
}
static struct cs_decl *cx_find_meth (struct cs_rec *r, unsigned char *p, long n, int kind)
{
  long i = 0;
  while (r && i < r->nmeth) {
    struct cs_decl *d = r->meth[i];
    if (d->mkind == kind && (kind != 1 || cs_eqb (d->name, d->nlen, p, n))) return d;
    i++;
  }
  return 0;
}
static struct cs_rec *cx_decl_cls (struct cs_rec *r, unsigned char *p, long n);
/* ---- overloads' keys (Q5) ---- */
/* the signature of a type in a key (never written): its kinds, const and volatile, a record by its tag */
static void cx_sig (struct cs_buf *b, struct cs_ty *t)
{
  struct cs_ty *c = cs_canon (t);
  int q = cs_quals (t) & (Q_CONST | Q_VOLATILE);
  if (c->k == TY_ARRAY) q = 0;
  if (q & Q_CONST) cs_b_byte (b, 'K');
  if (q & Q_VOLATILE) cs_b_byte (b, 'V');
  if (c->k == TY_PTR) { cs_b_byte (b, c->ref == 1 ? 'R' : c->ref == 2 ? 'O' : 'P'); cx_sig (b, c->to); return; }
  if (c->k == TY_FUNC) {
    long i = 0;
    cs_b_byte (b, 'F');
    cx_sig (b, c->to);
    while (i < c->np) { cs_b_byte (b, ','); cx_sig (b, cs_unqual (c->ps[i])); i++; }
    if (c->var) cs_b_str (b, ",...");
    cs_b_byte (b, 'E');
    return;
  }
  if (c->k == TY_STRUCT || c->k == TY_UNION || c->k == TY_ENUM) {
    cs_b_byte (b, 's');
    if (c->rec->tag) cs_b_bytes (b, c->rec->tag, c->rec->tlen); else cs_b_bytes (b, c->rec->loc, c->rec->llen);
    cs_b_byte (b, ';');
    return;
  }
  cs_b_byte (b, 'k');
  cs_b_ll (b, c->k);
  if (c->k == TY_ARRAY || c->k == TY_VECTOR || c->k == TY_BITINT || c->k == TY_UBITINT) { cs_b_byte (b, '_'); cs_b_ll (b, c->n); }
  if (c->to) { cs_b_byte (b, '_'); cx_sig (b, c->to); }
}
/* a function's key among the C layer's functions (never written in a tree: cl_vname writes its name): its class's tag and
   :: for a method, its name, then byte 1, its parameters' signatures, ;K for a const method, ;U and a number for a
   method of a class that is its unit's own (cs_rec's ownid), byte 2 */
static char *cx_vkey (struct cs_rec *r, unsigned char *p, long n, struct cs_ty *ft, int cnst)
{
  struct cs_buf b;
  struct cs_ty *c = cs_canon (ft);
  long i = 0;
  cs_b_init (&b);
  if (r) { cs_b_bytes (&b, r->tag, r->tlen); cs_b_str (&b, "::"); }
  cs_b_bytes (&b, p, n);
  cs_b_byte (&b, 1);
  while (i < c->np) { if (i) cs_b_byte (&b, ','); cx_sig (&b, cs_unqual (c->ps[i])); i++; }
  if (c->var) cs_b_str (&b, ",...");
  if (cnst) cs_b_str (&b, ";K");
  /* (a method of a class that is its unit's own: ;U and the class's number, so another unit's class of the name has
     other keys, its own methods: C->fn held one of them and the other class was written without its bodies) */
  if (r && r->ownid) { char u[24]; long q = r->ownid, j = 0, a; while (q) { u[j++] = '0' + q % 10; q = q / 10; } cs_b_str (&b, ";U"); a = j; while (a > 0) { a--; cs_b_byte (&b, u[a]); } }
  cs_b_byte (&b, 2);
  cs_b_byte (&b, 0);
  return (char *) b.p;
}
/* two function types of the same parameters, as C++ tells overloads apart (each one's own const aside) */
static int cx_same_ps (struct cs_ty *a, struct cs_ty *b)
{
  long i = 0;
  a = cs_canon (a);
  b = cs_canon (b);
  if (a->np != b->np || a->var != b->var) return 0;
  while (i < a->np) { if (!cs_same_ty (cs_unqual (a->ps[i]), cs_unqual (b->ps[i]))) return 0; i++; }
  return 1;
}
/* r's method (kind 1) of the name p, or its constructor (kind 2), of ft's parameters and that const; 0 if none */
static struct cs_decl *cx_find_sig (struct cs_rec *r, unsigned char *p, long n, int kind, struct cs_ty *ft, int cnst)
{
  long i = 0;
  while (r && i < r->nmeth) {
    struct cs_decl *d = r->meth[i];
    if (d->mkind == kind && (kind != 1 || cs_eqb (d->name, d->nlen, p, n)) && d->mconst == cnst && cx_same_ps (d->t, ft)) return d;
    i++;
  }
  return 0;
}
/* ---- overloads: the one a call means (Q5, the user's choices of 2026-12-09/11: C++'s ranking; a tie stops) ---- */
/* an argument's conversion to a parameter (C++'s implicit conversion sequence): ok, its rank (0 exact, 1 a promotion,
   2 a conversion, 3 a user-defined one (Q7), 4 an ellipsis's), qual 1 where it adds a qualifier (T * to const T *), refb
   the reference it binds (1 a T &, 2 a T &&, 3 a method's object), cvr the qualifiers of what that refers to, tobool a
   pointer's to bool; of a user-defined one ucf its constructor or conversion operator (0 where two tie) and r2 the rank
   of C's conversion after it */
struct cx_ics { int ok, rank, qual, refb, cvr, tobool; struct cs_decl *ucf; int r2; };
/* an argument's type as C++ has it: a comparison's or a logical operator's bool, a string literal's const char array */
static struct cs_ty *cx_arg_type (struct cs_ex *x)
{
  static char *bools[] = { "==", "!=", "<", ">", "<=", ">=", "&&", "||", 0 };
  long i = 0;
  if (x->k == E_BIN && x->name) while (bools[i]) { if (same (x->name, x->nlen, bools[i])) return cs_basic (TY_BOOL); i++; }
  if (x->k == E_UN && x->name && same (x->name, x->nlen, "!")) return cs_basic (TY_BOOL);
  if (x->k == E_STR && cs_canon (x->t)->k == TY_ARRAY) return cs_array_of (cs_qual (cs_canon (x->t)->to, Q_CONST), cs_canon (x->t)->n);
  return x->t;
}
static void cx_ics_none (struct cx_ics *s) { s->ok = 0; s->rank = 0; s->qual = 0; s->refb = 0; s->cvr = 0; s->tobool = 0; s->ucf = 0; s->r2 = 0; }
/* a user-defined conversion (Q7): the constructor (byctor) or the conversion operator f, r2 the rank of what follows it,
   amb where two tie; cx_nouser: none inside another (at most one a value) */
struct cx_uconv { struct cs_decl *f; int byctor, r2, amb; };
static int cx_nouser;
static void cx_user_find (struct cs_ex *x, struct cs_ty *at, struct cs_ty *pt, int ctx, struct cx_uconv *u);
/* the conversion of x (of the type at) to a value of the type pt */
static void cx_value_ics (struct cs_ex *x, struct cs_ty *at, struct cs_ty *pt, struct cx_ics *s)
{
  struct cs_ty *ac = cs_canon (at), *pc = cs_canon (cs_unqual (pt));
  int pk = pc->k, ak;
  cx_ics_none (s);
  /* (an object's transformations, exact: an array's first element's address, a function's address, its value) */
  if (ac->k == TY_ARRAY) ac = cs_ptr_to (ac->to);
  else if (ac->k == TY_FUNC) ac = cs_ptr_to (ac);
  ac = cs_canon (cs_unqual (ac));
  ak = ac->k;
  if (cs_same_ty (ac, pc)) { s->ok = 1; return; }
  if (ak == TY_PTR && pk == TY_PTR) {
    struct cs_ty *f = cs_canon (ac->to), *g = cs_canon (pc->to);
    int fq = cs_quals (ac->to) & (Q_CONST | Q_VOLATILE), gq = cs_quals (pc->to) & (Q_CONST | Q_VOLATILE);
    /* (batch 3: nullptr, a void * leaf, to any pointer: C++'s null pointer conversion, ostream (nullptr) of two) */
    if (x && x->k == E_TRAIT && !pc->ref) { s->ok = 1; s->rank = 2; return; }
    if (ac->ref || pc->ref || (fq & ~gq)) return;
    if (cs_same_ty (cs_unqual (f), cs_unqual (g))) { s->ok = 1; s->qual = fq != gq; return; }
    if (g->k == TY_VOID && f->k != TY_FUNC) { s->ok = 1; s->rank = 2; }
    /* (M2 Q18: a derived class's address to its base's, a conversion) */
    if (T->cxx && cs_is_rec (f) && cs_is_rec (g) && f->rec && g->rec && cx_derives (f->rec, g->rec)) { s->ok = 1; s->rank = 2; }
    return;
  }
  if (pk == TY_PTR) { if (!pc->ref && cs_is_npc (x)) { s->ok = 1; s->rank = 2; } return; }
  if (pk == TY_BOOL && (ak == TY_PTR || cs_k_int (ak) || cs_is_flt (ac))) { s->ok = 1; s->rank = 2; s->tobool = ak == TY_PTR; return; }
  if ((cs_k_int (ak) || cs_is_flt (ac)) && (cs_k_int (pk) || cs_is_flt (pc)) && pk != TY_ENUM && ak != TY_BITINT && ak != TY_UBITINT && pk != TY_BITINT && pk != TY_UBITINT) {
    s->ok = 1;
    s->rank = 2;
    if (pk == TY_INT && (ak == TY_BOOL || ak == TY_CHAR || ak == TY_SCHAR || ak == TY_UCHAR || ak == TY_SHORT || ak == TY_USHORT)) s->rank = 1;
    if (ak == TY_ENUM && cs_same_ty (ac->rec->promo ? ac->rec->promo : cs_basic (TY_INT), pc)) s->rank = 1;
    if (pk == TY_DOUBLE && ak == TY_FLOAT) s->rank = 1;
  }
  /* (C++: a class's value from another type or to another type: by a constructor or a conversion operator, Q7) */
  if (!s->ok && T->cxx && !cx_nouser && (ak == TY_STRUCT || ak == TY_UNION || pk == TY_STRUCT || pk == TY_UNION)) {
    struct cx_uconv u;
    cx_user_find (x, at, pt, 0, &u);
    if (u.f || u.amb) { s->ok = 1; s->rank = 3; s->ucf = u.f; s->r2 = u.r2; }
  }
}
/* the conversion of the argument a to the parameter type pt */
static void cx_ics (struct cs_ex *a, struct cs_ty *pt, struct cx_ics *s)
{
  struct cs_ty *pc = cs_canon (pt), *at, *rt;
  struct cs_ex *x = a;
  struct cx_ics v;
  int rq, aq, alike;
  while (x->k == E_PAREN && x->nk) x = x->kid[0];
  at = cx_arg_type (x);
  if (pc->k != TY_PTR || !pc->ref) { cx_value_ics (x, at, pt, s); return; }
  rt = pc->to;
  rq = cs_quals (rt) & (Q_CONST | Q_VOLATILE);
  aq = cs_quals (at) & (Q_CONST | Q_VOLATILE);
  alike = cs_same_ty (cs_unqual (cs_canon (rt)), cs_unqual (cs_canon (at)));
  cx_ics_none (s);
  s->refb = pc->ref;
  s->cvr = rq;
  /* (an object of its type, a bitfield aside, binds a T & directly; a const T & or a T && binds a value's temporary) */
  if (x->lv && alike && pc->ref == 1 && !(aq & ~rq) && !(x->k == E_MEM && x->fd && x->fd->width >= 0)) { s->ok = 1; return; }
  /* (M2 Q18: a derived class's object binds its base's reference, a conversion) */
  if (T->cxx && cs_is_rec (rt) && cs_is_rec (at) && cs_canon (at)->rec && cs_canon (rt)->rec && cx_derives (cs_canon (at)->rec, cs_canon (rt)->rec)
      && !(aq & ~rq) && (x->lv ? pc->ref == 1 : pc->ref == 2 || rq == Q_CONST)) { s->ok = 1; s->rank = 2; return; }
  if (pc->ref == 1 && rq != Q_CONST) return;
  if (pc->ref == 2 && x->lv) return;
  if (cs_is_rec (rt)) {
    if (alike) { s->ok = 1; return; }
    /* (a const T & or a T && bound to the temporary of a user-defined conversion to T, Q7) */
    if (T->cxx && !cx_nouser) {
      struct cx_uconv u;
      cx_user_find (x, at, cs_unqual (rt), 0, &u);
      if (u.f || u.amb) { s->ok = 1; s->rank = 3; s->ucf = u.f; s->r2 = u.r2; }
    }
    return;
  }
  cx_value_ics (x, at, cs_unqual (rt), &v);
  if (!v.ok) return;
  s->ok = 1;
  s->rank = v.rank;
  s->tobool = v.tobool;
}
/* 1 if s1 is the better conversion, -1 if s2 is, else 0 */
static int cx_ics_cmp (struct cx_ics *s1, struct cx_ics *s2)
{
  if (s1->rank != s2->rank) return s1->rank < s2->rank ? 1 : -1;
  /* (two user-defined ones: by C's conversion after them where they use the same function, else neither is better) */
  if (s1->rank == 3) {
    if (!s1->ucf || s1->ucf != s2->ucf || s1->r2 == s2->r2) return 0;
    return s1->r2 < s2->r2 ? 1 : -1;
  }
  if (s1->rank == 0 && s1->qual != s2->qual) return s1->qual ? -1 : 1;
  if (s1->refb && s2->refb) {
    /* (a T && bound to a value is better than a T &; then the reference to the less qualified) */
    if (s1->refb != 3 && s2->refb != 3 && s1->refb != s2->refb) return s1->refb == 2 ? 1 : -1;
    if (s1->cvr != s2->cvr) {
      if (!(s1->cvr & ~s2->cvr)) return 1;
      if (!(s2->cvr & ~s1->cvr)) return -1;
    }
  }
  if (s1->rank == 2 && s1->tobool != s2->tobool) return s1->tobool ? -1 : 1;
  return 0;
}
/* whether the candidate c takes the arguments a (na; a method's object of the qualifiers oq when obj): its
   conversions into s (s[0] the object's, s[1 + i] the argument i's) */
static int cx_viable (struct cs_decl *c, int obj, int oq, struct cs_ex **a, long na, struct cx_ics *s)
{
  struct cs_ty *ft = cs_canon (c->t);
  long i = 0;
  cx_ics_none (&s[0]);
  s[0].ok = 1;
  if (na < cx_nreq (c) || (na > ft->np && !ft->var)) return 0;
  if (obj) {
    if ((oq & Q_CONST) && !c->mconst) return 0;
    s[0].refb = 3;
    s[0].cvr = c->mconst ? Q_CONST : 0;
  }
  while (i < na) {
    if (i < ft->np) cx_ics (a[i], ft->ps[i], &s[i + 1]);
    else { cx_ics_none (&s[i + 1]); s[i + 1].ok = 1; s[i + 1].rank = 4; }
    if (!s[i + 1].ok) return 0;
    i++;
  }
  return 1;
}
/* the one of the n candidates c that a call with the arguments a (na) means: each of its conversions as good as any
   other viable one's and one better; csema stops where none takes them, or where two tie (ambiguous, as g++) */
static struct cs_decl *cx_rank (struct cs_decl **c, long n, long na, struct cx_ics *s, int *ok, struct node *where);
static struct cs_decl *cx_best (struct cs_decl **c, long n, int obj, int oq, struct cs_ex **a, long na, struct node *where)
{
  struct cx_ics *s = alloc (n * (na + 1) * sizeof (struct cx_ics));
  int *ok = alloc (n * sizeof (int));
  long i = 0, nok = 0;
  while (i < n) { ok[i] = cx_viable (c[i], obj, oq, a, na, &s[i * (na + 1)]); nok += ok[i]; i++; }
  if (!nok) cs_fail ("no overload of the name takes these arguments", where);
  return cx_rank (c, n, na, s, ok, where);
}
/* of the n candidates c, each viable one's (ok) conversions s (na + 1 a candidate), the best: each of its conversions as
   good as any other viable one's and one better; a tie stops */
static struct cs_decl *cx_rank (struct cs_decl **c, long n, long na, struct cx_ics *s, int *ok, struct node *where)
{
  long i = 0, j, k;
  while (i < n) {
    int best = ok[i];
    j = 0;
    while (best && j < n) {
      if (j != i && ok[j]) {
        int more = 0, less = 0;
        k = 0;
        while (k <= na) {
          int r = cx_ics_cmp (&s[i * (na + 1) + k], &s[j * (na + 1) + k]);
          if (r > 0) more = 1;
          if (r < 0) less = 1;
          k++;
        }
        if (less || !more) best = 0;
      }
      j++;
    }
    if (best) return c[i];
    i++;
  }
  cs_fail ("a call of an overloaded name that is ambiguous (two overloads take its arguments equally well)", where);
  return 0;
}
/* the declaration of the overloads of old (old, its prev, ...) with ft's parameters; 0 if none */
static struct cs_decl *cx_overload_of (struct cs_decl *old, struct cs_ty *ft)
{
  struct cs_decl *x = old;
  while (x) { if (x->k == DK_FUNC && cx_same_ps (x->t, ft)) return x; x = x->prev; }
  return 0;
}
/* the distinct overloads of d's name (d, its prev, ...: one of each parameters, the newest), into c (room 256) */
/* 1 if a and b are one function: itself, or of one full name (a redeclaration, extern "C" ones of one C name) */
static int cx_same_fn (struct cs_decl *a, struct cs_decl *b)
{
  long i = 0;
  if (a == b) return 1;
  if (a->nlen != b->nlen) return 0;
  while (i < a->nlen) { if (a->name[i] != b->name[i]) return 0; i++; }
  return 1;
}
static long cx_overloads (struct cs_decl *d, struct cs_decl **c, struct node *where)
{
  long n = 0, i;
  while (d) {
    if (d->k == DK_FUNC) {
      i = 0;
      /* (a redeclaration is the function again; one of another namespace with the same parameters, which a
         using-directive or -declaration shows beside it, is another function: Q9) */
      struct cs_decl *t = d->ualias ? d->ualias : d;
      while (i < n && !(cx_same_ps (c[i]->t, d->t) && cx_same_fn (c[i]->ualias ? c[i]->ualias : c[i], t))) i++;
      if (i == n) { if (n == 256) cs_fail ("not yet: more than 256 overloads of one name", where); c[n++] = d; }
    }
    d = d->prev;
  }
  return n;
}
static int cx_has_overloads (struct cs_decl *d)
{
  struct cs_decl *x = d->prev;
  if (!T->cxx || d->k != DK_FUNC || d->builtin) return 0;
  while (x) { if (x->k == DK_FUNC && !cx_same_ps (x->t, d->t)) return 1; x = x->prev; }
  return 0;
}
/* a C++ function's key (Q5): one of C's linkage (extern "C", an asm label, main, a builtin) keeps its plain name, so
   does one without parameters; any other is keyed by its parameters (cx_vkey), and cl_vname writes its name */
static void cx_fn_named (struct cs_decl *d, struct cs_decl *was, struct node *where)
{
  struct cs_ty *c = cs_canon (d->t);
  struct cs_decl *x;
  d->clink = (d->sp && (d->sp->linkc || d->sp->asmlabel)) || (was && was->clink) || same (d->name, d->nlen, "main") || d->builtin;
  /* (clink 2: of an asm label, its own or of the declaration it redeclares: glibc's C++ overloads of memchr, each its
     asm label's, redeclared by an extern inline definition) */
  if ((d->sp && d->sp->asmlabel) || (was && was->clink == 2)) d->clink = 2;
  if (!d->clink && (c->np || c->var) && !cx_usual_op (d)) d->mkey = cx_vkey (0, d->name, d->nlen, d->t, 0);
  if (d->mkey || d->clink == 2) return;
  /* (two overloads that both keep the plain name: an extern "C" one and one without parameters, two extern "C" ones) */
  x = d->prev;
  while (x) {
    if (x->k == DK_FUNC && !x->mkey && x->clink != 2 && !cx_same_ps (x->t, d->t))
      cs_fail ("not yet: two overloads of one name that both keep the plain name (extern \"C\" ones, or one without parameters)", where);
    x = x->prev;
  }
}
/* a function declared outside a class (id its declarator): = delete keeps it from every call (Q8); = default is
   only a class's member's */
static void cx_fn_defdel (struct cs_decl *d, struct node *id)
{
  long q = 1;
  while (q < id->count) {
    if (cs_is (id->kids[q], "= delete")) d->mdel = 1;
    if (cs_is (id->kids[q], "= default")) cs_fail ("= default of a function that is no class's member", id);
    q++;
  }
}
static int cx_plain_copy (struct cs_rec *r);
static int cx_own_copy (struct cs_rec *r);
static void cx_impl_copies (struct cs_rec *r, struct node *where);
static void cx_impl_assigns (struct cs_rec *r, struct node *where);
static int cx_is_copy_ctor (struct cs_decl *d, struct cs_rec *r);
static int cx_is_copy_assign (struct cs_decl *d, struct cs_rec *r);
static struct node *cx_impl_node (struct cs_rec *r, int kind, struct node *where);
static struct cs_decl *cx_impl_add (struct cs_rec *r, int kind, int mark, struct node *where);
static int cx_member (struct node *m, struct cs_rec *r);
static int cx_plain_assign (struct cs_rec *r);
static struct cs_decl *cx_structor_of (struct cs_rec *r, int kind);
/* the class of t's items where t is an array of a class with a constructor (kind 2) or destructor (3), else 0 */
static struct cs_rec *cx_arr_class (struct cs_ty *t, int kind)
{
  struct cs_ty *c = cs_canon (t);
  if (c->k != TY_ARRAY) return 0;
  while (c->k == TY_ARRAY) c = cs_canon (c->to);
  return cx_class_with (c, kind);
}
/* r's destructor, where an object of r is destroyed: one csema does not make yet stops */
static void cx_usable_dtor (struct cs_rec *r, struct node *where)
{
  struct cs_decl *d = cx_structor_of (r, 3);
  if (d && d->mnoty) cs_fail ("not yet: an array of a class with a constructor or destructor", where);
}
/* d, a function a call names (0 none): one = delete stops, as g++ does (Q8) */
static struct cs_decl *cx_usable (struct cs_decl *d, struct node *where)
{
  if (d && d->mnoty) cs_fail ("not yet: an array of a class with a constructor or destructor", where);
  if (d && d->mdel) cs_fail ("a call of a deleted function (= delete)", where);
  /* (Q15: one that is not public, where its class's members and friends are not read; M2 Q24: one a using-declaration
     brought, the using's: cx_call_pick) */
  if (!cx_noacc) cx_acc_fn (d, where);
  return d;
}
/* the constructor of r that the arguments a (na) mean; 0 if r has none; copy: a copy-initialization's (F f = 4, no
   explicit one, Q7) */
static struct cs_decl *cx_pick_ctor (struct cs_rec *r, struct cs_ex **a, long na, struct node *where, int copy)
{
  struct cs_decl *c[256];
  long n = 0, i = 0;
  /* (a copy or a move of an object of r: the copy and move constructors C++ makes, where it makes them, Q8's 2a; of an
     object of a class derived from r too, a base's copy in its class's: Q22 (b), a virtual base's in the most derived) */
  if (na == 1 && cs_is_rec (a[0]->t) && (cs_canon (a[0]->t)->rec == r || cx_derives (cs_canon (a[0]->t)->rec, r))
      && !cx_plain_copy (r) && !cx_own_copy (r)) cx_impl_copies (r, where);
  while (i < r->nmeth) {
    if (r->meth[i]->mkind == 2 && !(copy && r->meth[i]->mexpl)) { if (n == 256) cs_fail ("not yet: more than 256 constructors of one class", where); c[n++] = r->meth[i]; }
    i++;
  }
  if (copy && !n) cs_fail ("a copy-initialization of a class whose constructors are explicit", where);
  if (n < 2) return cx_usable (n ? c[0] : 0, where);
  return cx_usable (cx_best (c, n, 0, 0, a, na, where), where);
}
/* 1 if the method or constructor d has a name with its parameters' types (one of overloads, not the one without) */
static int cx_named_by_types (struct cs_decl *d)
{
  struct cs_ty *ft = cs_canon (d->t);
  long i = 0, n = 0;
  while (i < d->cls->nmeth) {
    struct cs_decl *m = d->cls->meth[i];
    if (m->mkind == d->mkind && (d->mkind != 1 || cs_eqb (m->name, m->nlen, d->name, d->nlen))) n++;
    i++;
  }
  return n > 1 && (ft->np || ft->var || d->mconst);
}
/* the call of f (a function's name, or a method named on an object) with the arguments a (na): of overloads, the one
   that they mean (f's declaration then that one) */
/* ---- argument-dependent lookup (Q9) ---- */
/* c (n of them) and the function d, if it is none of them (itself, a using-declaration's of it) */
static long cx_add_fn (struct cs_decl **c, long n, struct cs_decl *d, struct node *where)
{
  long i = 0;
  struct cs_decl *t = d->ualias ? d->ualias : d;
  /* (Q15: or one of its redeclarations, the same full name and parameters: a friend function first declared in its class,
     declared again in the namespace) */
  while (i < n) { struct cs_decl *x = c[i]->ualias ? c[i]->ualias : c[i]; if (x == t || (x->k == DK_FUNC && t->k == DK_FUNC && cx_same_fn (x, t) && cx_same_ps (x->t, t->t))) return n; i++; }
  if (n == 256) cs_fail ("not yet: more than 256 overloads of one name", where);
  c[n] = d;
  return n + 1;
}
/* the functions of the name p in the namespaces of the arguments' classes and enums (a pointer's, a reference's to one
   too), into cx_adl_c (cx_adl_n of them) */
static void cx_adl (unsigned char *p, long n, struct cs_ex **a, long na, struct node *where)
{
  struct cs_nsp *seen[64];
  long ns = 0, i = 0, j;
  cx_adl_n = 0;
  while (i < na) {
    struct cs_ty *t = cs_canon (a[i]->t);
    while (t->k == TY_PTR || t->k == TY_ARRAY) t = cs_canon (t->to);
    /* (Q15: its class's friend functions that only this lookup finds) */
    if ((t->k == TY_STRUCT || t->k == TY_UNION) && t->rec) cx_adl_friends (t->rec, p, n, where);
    if ((t->k == TY_STRUCT || t->k == TY_UNION || t->k == TY_ENUM) && t->rec && t->rec->nsp && t->rec->nsp->full) {
      struct cs_nsp *s = t->rec->nsp;
      j = 0;
      while (j < ns && seen[j] != s) j++;
      if (j == ns && ns < 64) {
        struct cs_bind *b = cs_lookup_in (s, p, n, 0);
        seen[ns++] = s;
        if (cs_is_fnbind (b)) {
          struct cs_decl *x = b->v;
          while (x) { if (x->k == DK_FUNC) cx_adl_n = cx_add_fn (cx_adl_c, cx_adl_n, x, where); x = x->prev; }
        }
      }
    }
    i++;
  }
}
static struct cs_ex *cx_call_pick (struct cs_ex *f, struct cs_ex **a, long na, struct node *where)
{
  struct cs_decl *c[256], *d;
  long n = 0, i = 0, nadl = cx_adl_n;
  cx_adl_n = 0;
  /* (Q13: a static method, Pool::left (), left () in its class: of its class's static methods of its name) */
  if (f->k == E_REF && f->d && f->d->k == DK_FUNC && f->d->cls && f->d->mstatic) {
    struct cs_rec *r = f->d->cls;
    while (i < r->nmeth) {
      struct cs_decl *m = r->meth[i];
      if (m->mkind == 1 && m->mstatic && cs_eqb (m->name, m->nlen, f->d->name, f->d->nlen)) { if (n == 256) cs_fail ("not yet: more than 256 overloads of one method", where); c[n++] = m; }
      i++;
    }
    d = cx_usable (n < 2 ? f->d : cx_best (c, n, 0, 0, a, na, where), where);
    f->d = d;
    f->t = d->t;
    return f;
  }
  if (f->k == E_REF && f->d && f->d->k == DK_FUNC && !f->d->builtin) {
    f->ovl = 0;
    n = cx_overloads (f->d, c, where);
    /* (Q9: the functions argument-dependent lookup found, and a using-declaration's: the function it is) */
    while (i < nadl) { n = cx_add_fn (c, n, cx_adl_c[i], where); i++; }
    if (n < 2) d = cx_usable (n ? c[0] : f->d, where);
    else d = cx_usable (cx_best (c, n, 0, 0, a, na, where), where);
    if (d->ualias) d = d->ualias;
    f->d = d;
    f->t = d->t;
    f->name = d->name;
    f->nlen = d->nlen;
    return f;
  }
  if (f->k == E_MEM && f->d && f->d->cls && f->d->mkind == 1) {
    struct cs_rec *r = f->d->cls;
    struct cs_ex *o = f->kid[0];
    int oq;
    while (i < r->nmeth) {
      struct cs_decl *m = r->meth[i];
      if (m->mkind == 1 && cs_eqb (m->name, m->nlen, f->d->name, f->d->nlen)) { if (n == 256) cs_fail ("not yet: more than 256 overloads of one method", where); c[n++] = m; }
      i++;
    }
    /* (M2 Q24: the functions a using-declaration brings, beside the class's own of the name) */
    if (f->usg && f->usg->from != r) {
      struct cs_rec *ur = f->usg->from;
      i = 0;
      while (i < ur->nmeth) {
        struct cs_decl *m = ur->meth[i];
        if (m->mkind == 1 && cs_eqb (m->name, m->nlen, f->d->name, f->d->nlen)) { if (n == 256) cs_fail ("not yet: more than 256 overloads of one method", where); c[n++] = m; }
        i++;
      }
    }
    /* (Q13: a static method named on an object, a.left (): Pool::left, the object not passed (nor its value needed)) */
    {
      long k = 0, ns = 0;
      while (k < n) { if (c[k]->mstatic) ns++; k++; }
      if (ns && ns != n) cs_fail ("not yet: overloads of a static method and one that is not", where);
    }
    if (f->d->mstatic) {
      if (!cx_plain_obj (o)) cs_fail ("not yet: a static member named on an object that is more than a name", where);
      d = cx_usable (n < 2 ? f->d : cx_best (c, n, 0, 0, a, na, where), where);
      return cs_ref (d);
    }
    if (n < 2 && !f->usg) { cx_usable (f->d, where); return f; }
    oq = f->arrow ? cs_quals (cs_canon (o->t)->to) : cs_quals (o->t);
    if (n < 2) d = f->d;
    else d = cx_best (c, n, 1, oq, a, na, where);
    /* (M2 Q24: one a using-declaration brought: its access the using's, called by its class's name on the object as
       its base, Counter::add) */
    if (f->usg && d->cls == f->usg->from) {
      struct cs_rec *objr = cs_canon (f->arrow ? cs_canon (o->t)->to : o->t)->rec;
      cx_using_acc (f->usg->in, f->usg, where);
      cx_noacc++;
      cx_usable (d, where);
      cx_noacc--;
      if (objr && objr != d->cls) {
        int ar = f->arrow;
        cx_nohop++;
        f->kid[0] = cx_up_to (o, &ar, objr, d->cls);
        cx_nohop--;
        f->arrow = ar;
        f->qcls = d->cls;
      }
    } else cx_usable (d, where);
    f->d = d;
    f->t = d->t;
  }
  return f;
}
/* a method declared or defined in r's body, or defined outside it (defn: its fun def; outside: there, so its class
   declares it); a method of another method's name whose parameters or const differ is an overload (Q5) */
static int cx_conv_canon (struct cs_dinfo *dinf, struct cs_ty *t, struct node *where);
/* C++ (M2 Q19, the user's (a) of 2026-12-20): a method d just declared in r's body: virtual where it says so or where it
   overrides a virtual function of a base (the same name, parameter types and const: g++'s rule, its result the same);
   an override takes its base function's slot and name, a new one the next slot; its class dynamic */
/* M2 Q21: b's virtual function (or its bases', the first in their order) that d (of a derived class) overrides, or 0 */
static struct cs_decl *cx_virt_in (struct cs_rec *b, struct cs_decl *d)
{
  long i = 0;
  int k = 0;
  while (b && i < b->nmeth) {
    struct cs_decl *x = b->meth[i++];
    if (x->mkind == 1 && x->mvirt && cs_eqb (x->name, x->nlen, d->name, d->nlen) && x->mconst == d->mconst
        && cx_same_ps (cs_canon (x->t), cs_canon (d->t)) && cs_canon (x->t)->var == cs_canon (d->t)->var) return x;
  }
  while (b && k < b->nbase) { struct cs_decl *x = cx_virt_in (b->bases[k++], d); if (x) return x; }
  return 0;
}
static void cx_virt_decl (struct cs_rec *r, struct cs_decl *d, struct cs_spec *spc, struct node *where)
{
  struct cs_rec *b = cs_prim (r);
  struct cs_decl *m = 0;
  int prim = 1, k = 0;
  while (b && !m) {
    long i = 0;
    while (i < b->nmeth && !m) {
      struct cs_decl *x = b->meth[i++];
      if (x->mkind == 1 && x->mvirt && cs_eqb (x->name, x->nlen, d->name, d->nlen) && x->mconst == d->mconst
          && cx_same_ps (cs_canon (x->t), cs_canon (d->t)) && cs_canon (x->t)->var == cs_canon (d->t)->var) m = x;
    }
    b = cs_prim (b);
  }
  /* (M2 Q21: one of a later base's (a secondary vtable's): the override's name its, a new slot of the class's own vtable,
     as g++ gives one) */
  /* (M2 Q22a: every base but the primary one) */
  while (!m && k < r->nbase) { if (k != r->pk || !cs_prim (r)) { m = cx_virt_in (r->bases[k], d); prim = 0; } k++; }
  /* (Q22 (b): one of a virtual base's that the primary base has, a new slot too) */
  for (k = 0; !m && k < r->nvb; k++) { m = cx_virt_in (r->vb[k], d); prim = 0; }
  if (!m) prim = 1;
  if (m) {
    if (!cs_compatible (cs_canon (m->t)->to, cs_canon (d->t)->to)) cs_fail ("not yet: an override whose result differs from its base function's (a covariant result: a question to come)", where);
    if (m->mfinal) cs_fail ("an override of a final function (g++: overriding final function)", where);
    d->mvirt = 1;
    d->vslot = prim ? m->vslot : r->nvirt++;
    d->mover = m->mover ? m->mover : m;
  } else if (spc->virt) {
    d->mvirt = 1;
    d->vslot = r->nvirt++;
  }
  if ((spc->vspec & 1) && !m) cs_fail ("a method marked override that overrides nothing (g++: marked 'override', but does not override)", where);
  if ((spc->vspec & 2) && !d->mvirt) cs_fail ("a method marked final that is not virtual (g++: marked 'final', but is not virtual)", where);
  if (spc->vspec & 2) d->mfinal = 1;
  if (d->mvirt && !r->dyn) {
    r->dyn = 1;
    /* (a base without a vptr goes after the class's: an address of it is the object's plus the vptr's bytes; an empty
       one stays at 0: cs_layout, batch 3) */
  }
}
static struct cs_decl *cx_method_of (struct cs_rec *r, struct cs_spec *spc, struct cs_ty *t, struct cs_dinfo *dinf, struct node *defn, struct node *where)
{
  int conv = cx_conv_canon (dinf, t, where);
  struct cs_decl *d = cx_find_sig (r, dinf->name, dinf->nlen, 1, t, T->dconst);
  if (spc->expl && !conv) cs_fail ("explicit on a method that is no conversion operator", where);
  if ((spc->virt || spc->vspec) && spc->sc == SC_STATIC) cs_fail ("a static method that is virtual (g++: cannot be declared both 'virtual' and 'static')", where);
  if (spc->virt && T->currec != r) cs_fail ("virtual outside a class declaration (g++: 'virtual' outside class declaration)", where);
  if (spc->virt && cs_canon (cs_canon (t)->to)->isauto) cs_fail ("a virtual function whose result is auto (g++: cannot have a deduced return type)", where);
  if (spc->sc == SC_STATIC && T->dconst) cs_fail ("a static method that is const", where);
  if (spc->istypedef) cs_fail ("not yet: a typedef in a class", where);
  if (d) {
    if (!cs_compatible (d->t, t)) cs_fail ("a method declared again with another result type", where);
    if (defn && d->mdef) cs_fail ("a method defined twice", where);
  } else {
    if (!r->tag) cs_fail ("not yet: a method of a class without a name", where);
    d = alloc (sizeof (struct cs_decl));
    d->k = DK_FUNC;
    d->name = dinf->name;
    d->nlen = dinf->nlen;
    d->t = t;
    d->cls = r;
    d->mkind = 1;
    d->mconst = T->dconst;
    d->mkey = cx_vkey (r, dinf->name, dinf->nlen, t, T->dconst);
    d->sp = alloc (sizeof (struct cs_spec));
    *d->sp = *spc;
    d->conv = conv;
    d->mexpl = spc->expl;
    d->mstatic = spc->sc == SC_STATIC;
    d->macc = r->acc;
    cx_add_meth (r, d);
    if (T->currec == r) cx_virt_decl (r, d, spc, where);
  }
  /* (Q17: constexpr, the mark; auto for the result, found from its returns) */
  if (spc->cexpr) d->cexpr = 1;
  if (cs_canon (cs_canon (t)->to)->isauto) { if (!defn) cs_fail ("not yet: a method whose result is auto, declared apart from its definition (Q17)", where); d->cxauto = 1; }
  if (defn) { d->mdef = defn; d->ps = dinf->ps; d->np = dinf->np; d->off = c_off_of (dinf->where); d->inl = spc->inl; }
  cx_dflt_add (d, dinf->ps, dinf->np, 0, where);
  return d;
}
static void cx_method_body (struct cs_decl *d);
static int cx_lazy (struct cs_decl *d);
static long cx_off_in (struct node *n);
/* the constructor (kind 2) or the destructor (kind 3) of r, or 0 */
static struct cs_decl *cx_structor_of (struct cs_rec *r, int kind) { return r ? cx_find_meth (r, 0, 0, kind) : 0; }
/* the record of a class type with a constructor or a destructor (kind 0 either), or 0 */
static struct cs_rec *cx_class_with (struct cs_ty *t, int kind)
{
  struct cs_ty *c = cs_canon (t);
  if (!T->cxx || (c->k != TY_STRUCT && c->k != TY_UNION) || !c->rec) return 0;
  if (kind) return cx_structor_of (c->rec, kind) ? c->rec : 0;
  return cx_structor_of (c->rec, 2) || cx_structor_of (c->rec, 3) ? c->rec : 0;
}
/* a constructor (ctor) or the destructor (dtor) of r, in its class or outside it (F::F, F::~F): a function of
   no type of its own (void), named as the class (~ and the class for the destructor), its parameters, its body
   read when the class is complete (cx_class_done) or where it is defined outside it (Q2, 2026-12-05) */
static struct cs_decl *cx_structor (struct cs_rec *r, struct node *n, int outside)
{
  int kind = cs_is (n, "dtor") ? 3 : 2;
  struct node *pl = n->kids[1], *fn = nd ("()"), *last = n->kids[n->count - 1], *sp = nd ("specs");
  struct cs_dinfo dinf;
  struct cs_spec spc;
  struct cs_ty *t;
  struct cs_decl *d;
  int hasbody = cs_is (last, "block");
  long i = 0;
  if (!r->tag) cs_fail ("not yet: a constructor or destructor of a class without a name", n);
  nd_add (fn, nd_text (r->tag, r->tlen));
  while (i < pl->count) { nd_add (fn, pl->kids[i]); i++; }
  nd_add (sp, nd ("void"));
  cs_type_of_specs (sp, &spc);
  dinf.name = 0; dinf.nlen = 0; dinf.ps = 0; dinf.np = 0; dinf.fn = 0; dinf.kr = 0; dinf.where = 0;
  T->dqual = 0; T->dconst = 0;
  t = cs_declarator (fn, spc.t, &dinf, &spc);
  /* (constructors of other parameters are overloads (Q5); the destructor is one) */
  d = kind == 2 ? cx_find_sig (r, 0, 0, 2, t, 0) : cx_structor_of (r, 3);
  if (d) {
    if (hasbody && d->mdef) cs_fail ("a constructor or destructor defined twice", n);
  } else {
    if (outside) cs_fail ("a constructor or destructor its class does not declare", n);
    d = alloc (sizeof (struct cs_decl));
    d->k = DK_FUNC;
    d->t = t;
    d->cls = r;
    d->mkind = kind;
    if (kind == 2) { d->name = r->tag; d->nlen = r->tlen; }
    else {
      unsigned char *w = alloc (r->tlen + 1);
      long j = 0;
      w[0] = '~';
      while (j < r->tlen) { w[j + 1] = r->tag[j]; j++; }
      d->name = w;
      d->nlen = r->tlen + 1;
    }
    d->mkey = cx_vkey (r, d->name, d->nlen, t, 0);
    d->sp = alloc (sizeof (struct cs_spec));
    *d->sp = spc;
    d->mexpl = cs_is (n, "ctor explicit") || cs_is (n, "ctor explicit constexpr");
    /* (Q17's follow-ups: a constexpr constructor, which csema runs for a constexpr object: the mark constexpr) */
    d->cexpr = cs_is (n, "ctor constexpr") || cs_is (n, "ctor explicit constexpr");
    d->macc = r->acc;
    cx_add_meth (r, d);
    /* (M2 Q20 (a): a destructor virtual where it says so or where a base's is) */
    if (kind == 3) cx_vdtor_decl (r, d, n);
  }
  if (kind == 3 && dinf.np) cs_fail ("a destructor with parameters", n);
  /* (a pure destructor declared without a body: its parameters noted, none) */
  if (kind == 3 && d->mpure && !hasbody) { d->ps = dinf.ps; d->np = dinf.np; }
  cx_dflt_add (d, dinf.ps, dinf.np, 0, n);
  /* (= delete: a call of it stops csema; the tree has it under its class marked delete, no body, Q8's 3) */
  if (cs_is (last, "= delete")) { d->mdel = 1; d->ps = dinf.ps; d->np = dinf.np; }
  if (cs_is (last, "= default")) {
    /* (= default: the member C++ would make, its body made so, the mark default, Q8's 3) */
    int k = kind == 3 ? 5 : !dinf.np ? 0 : cx_is_copy_ctor (d, r) ? (cs_canon (cs_canon (d->t)->ps[0])->ref == 2 ? 2 : 1) : -1;
    if (k < 0) cs_fail ("= default of a constructor that is none C++ makes", n);
    if (outside) cs_fail ("not yet: = default outside the class", n);
    d->mimpl = 2;
    d->mdk = k;
    d->mdwhere = n;
    return d;
  }
  if (hasbody) { d->mdef = n; d->ps = dinf.ps; d->np = dinf.np; d->off = cx_off_in (n->kids[0]); }
  return d;
}
static struct cs_ex **cx_ctor_args (struct cs_decl *c, struct cs_ex **a, long *pna, struct node *where);
/* the class value of t's copy or move constructor (an xvalue x picks the move one) that copies x, an object */
static struct cs_ex *cx_copy_value (struct cs_ty *t, struct cs_ex *x, struct node *src)
{
  struct cs_decl *k = cx_pick_ctor (cs_canon (t)->rec, &x, 1, src, 1);
  struct cs_ex *e = cs_mk (E_CONSTRUCT, cs_unqual (t), 0);
  long n1 = 1;
  e->d = k;
  e->kid = cx_ctor_args (k, &x, &n1, src);
  e->nk = n1;
  e->room = n1 + 1;
  e->src = src;
  return e;
}
/* C++ (Q8's step C): an argument of a class with copy members by value, from an object: a class value its copy or move
   constructor builds (f / (Buf const Buf & reference / a & address)), the caller's temporary, which ttpc passes by its
   address; a class value or a call's class result is that temporary already (0: as C). An object of a class with a
   destructor and no copy members: not yet (ttpc would copy its bytes into a temporary it destroys) */
static struct cs_ex *cx_byval_arg (struct cs_ty *pt, struct cs_ex *a)
{
  struct cs_ty *c = cs_canon (pt);
  struct cs_rec *r;
  struct cs_ex *x = a;
  if (!(c->k == TY_STRUCT || c->k == TY_UNION) || !c->rec) return 0;
  r = c->rec;
  while (x->k == E_PAREN && x->nk) x = x->kid[0];
  if (x->k == E_CALL || x->k == E_CONSTRUCT) return 0;
  if (!cs_is_rec (x->t) || cs_canon (x->t)->rec != r || !(x->lv || x->xv)) return 0;
  if (cx_plain_copy (r)) {
    if (cx_class_with (pt, 3)) cs_fail ("not yet: an object of a class with a destructor and no copy members passed by value (question 8's step C)", a->src);
    return 0;
  }
  return cx_copy_value (pt, x, a->src);
}
/* a constructor or destructor defined outside its class (F::F (int fd) : ... { }, F::~F () { }) */
static void cx_outside_structor (struct node *n)
{
  struct node *q = n->kids[0];
  struct cs_rec *r;
  struct cs_decl *d;
  if (!cs_is (q, "::")) cs_fail ("a constructor outside its class without its class's name", n);
  {
    /* (Q9: io::F::F, a class of a namespace) */
    struct cs_nsp *qs;
    cs_qual_split (q, &qs, &r);
  }
  if (!r || !r->complete) cs_fail ("a constructor of no class", q->kids[0]);
  if (!cx_structor_of (r, cs_is (n, "dtor") ? 3 : 2)) cs_fail ("a constructor or destructor its class does not declare", q);
  d = cx_structor (r, n, 1);
  cx_method_body (d);
}
/* the arguments of the nodes a (na of them), each read once */
static struct cs_ex **cx_args_of (struct node **a, long na)
{
  struct cs_ex **x = alloc ((na + 1) * sizeof (struct cs_ex *));
  long i = 0;
  while (i < na) { x[i] = cs_ex_of (a[i]); i++; }
  return x;
}
/* ---- default arguments (Q12, the user's (c) of 2026-12-17): a parameter's default is kept in the definition as the
   parameter's value (by: / int / 10), documentation only; every call writes all its arguments out (scale / 2 / 10 / 0),
   a left-out one as a copy of the default, read where the function is declared (its names the declaration's: one a local
   of the caller hides stops csema). The defaults of a function's declarations add up (area's h = 2, then w = 3); a
   pointer to a function has none ---- */
/* the default argument n of a parameter of the type pt, read where its function is declared */
static struct cs_ex *cx_dflt_read (struct node *n, struct cs_ty *pt)
{
  struct cs_ex *e;
  if (!T->cxx) cs_fail ("a default argument in C", n);
  if (cs_is (n, "{}") || cs_is (n, "{")) cs_fail ("not yet: a default argument in braces", n);
  T->exdepth++;
  e = cs_ex_of (n);
  T->exdepth--;
  if (!e->src) e->src = n;
  return e;
}
/* the defaults of a declaration of d (its parameters ps, np of them; was the declaration it redeclares, 0 none) added
   to d's (shared with was's): each parameter's from the declaration that gives it */
static void cx_dflt_add (struct cs_decl *d, struct cs_pdecl *ps, long np, struct cs_decl *was, struct node *where)
{
  long i = 0;
  int seen = 0;
  if (was && was != d && was->dfl && !d->dfl && cs_canon (was->t)->np == np) d->dfl = was->dfl;
  while (i < np) {
    if (ps && ps[i].dx) {
      if (!d->dfl) d->dfl = alloc (2 * (np + 1) * sizeof (struct cs_ex *));
      /* (one default a parameter: another declaration's for it stops, as g++; the same declaration read again is none) */
      if (d->dfl[i] && d->dfl[i]->src != ps[i].dx->src) cs_fail ("a parameter's default argument given again (one declaration gives it)", where);
      d->dfl[i] = ps[i].dx;
    }
    i++;
  }
  if (!d->dfl) return;
  if (was && was != d && !was->dfl && cs_canon (was->t)->np == np) was->dfl = d->dfl;
  i = 0;
  while (i < np) {
    struct cs_ty *pt = cs_canon (d->t)->ps[i];
    if (d->dfl[i]) {
      seen = 1;
      /* (as the definition writes it: the value a call passes, converted to the parameter's type) */
      if (!d->dfl[np + 1 + i]) d->dfl[np + 1 + i] = cs_param_conv (pt, cx_dflt_copy (d->dfl[i], where));
    }
    else if (seen) cs_fail ("a parameter without a default argument after one with one", where);
    i++;
  }
}
/* the value the definition of d writes as its parameter i's (its default converted), 0 none */
static struct cs_ex *cx_dflt_written (struct cs_decl *d, long i)
{
  long np = cs_canon (d->t)->np;
  if (!d->dfl || i >= np || !d->dfl[i]) return 0;
  return d->dfl[np + 1 + i];
}
/* how many arguments a call of d needs: its parameters before the first with a default */
static long cx_nreq (struct cs_decl *d)
{
  long n = cs_canon (d->t)->np;
  if (d->dfl) while (n > 0 && d->dfl[n - 1]) n--;
  return n;
}
/* a copy of the default argument e for one call: its own nodes (a subtree is not shared between calls); a name in it
   that a local or parameter of the caller hides stops csema (the tree would name the local) */
static struct cs_ex *cx_dflt_copy (struct cs_ex *e, struct node *where)
{
  struct cs_ex *c;
  long i = 0;
  if (!e) return 0;
  c = alloc (sizeof (struct cs_ex));
  *c = *e;
  if (e->kid) {
    c->room = e->room > e->nk ? e->room : e->nk + 1;
    c->kid = alloc ((c->room + 1) * sizeof (struct cs_ex *));
    while (i < e->nk) { c->kid[i] = cx_dflt_copy (e->kid[i], where); i++; }
  }
  if (e->k == E_REF && e->d && e->d->name && e->d->k != DK_PARAM) {
    struct cs_bind *b = cs_nlook_b (e->d->name, e->d->nlen, 0);
    if (b && b->level > 0 && b->v != e->d) cs_fail ("not yet: a default argument naming what a local or parameter of the caller hides", where);
  }
  return c;
}
/* the arguments of a call of d, *pa (na of them), with the defaults of the parameters it leaves out after them (a new
   array in *pa); their count */
static long cx_dflt_fill (struct cs_decl *d, struct cs_ex ***pa, long na, struct node *where)
{
  struct cs_ty *ft = cs_canon (d->t);
  struct cs_ex **x;
  long i = 0;
  if (!T->cxx || ft->k != TY_FUNC || na >= ft->np) return na;
  if (!d->dfl || !d->dfl[na]) {
    if (ft->proto && !d->builtin) cs_fail ("a call that leaves out an argument whose parameter has no default", where);
    return na;
  }
  x = alloc ((ft->np + 1) * sizeof (struct cs_ex *));
  while (i < na) { x[i] = (*pa)[i]; i++; }
  while (i < ft->np) { x[i] = cx_dflt_copy (d->dfl[i], where); i++; }
  *pa = x;
  return ft->np;
}
/* the call of method d on the object o (an lvalue of its class, this one's member or a variable), the arguments
   a (na of them), converted to its parameters' types: o / F / 1 (a constructor), b / ~F / . */
static struct cs_ex *cx_call_on (struct cs_ex *o, struct cs_decl *d, struct cs_ex **a, long na, struct node *where)
{
  struct cs_ex *m = cs_mk1 (E_MEM, d->t, 0, o), *e;
  struct cs_ty *ft = cs_canon (d->t);
  long i = 0;
  m->name = d->name;
  m->nlen = d->nlen;
  m->d = d;
  na = cx_dflt_fill (d, &a, na, where);
  if (na != ft->np) cs_fail ("a constructor's or method's arguments not one for each parameter", where);
  cx_auto_used (ft, where);
  e = cs_mk (E_CALL, cs_unqual (ft->to), 0);
  cs_add (e, cs_rv (m));
  while (i < na) { cs_add (e, cs_param_conv (ft->ps[i], a[i])); i++; }
  return e;
}
/* this object's field named by nm, written alone (bare) unless a local or parameter has its name (this / fd) */
static struct cs_ex *cx_this_field (struct node *nm)
{
  struct cs_bind *b = cs_lookup_b (nm->text, nm->len, 0);
  struct cs_ex *th = cs_rv (cs_ref (T->fn->thisd)), *e = cs_member_of (th, 1, nm), *x = e;
  /* (a member C++ makes has no local but other: its body may be read where a function's locals are in scope, Q8) */
  if (b && b->level > 0 && (!T->fn->mimpl || cs_eqb (nm->text, nm->len, (unsigned char *) "other", 5))) return e;
  while (x->k == E_MEM && x->nk && x->kid[0] != th) x = x->kid[0];
  x->bare = 1;
  return e;
}
/* (Q22 (b)) 1 if the class v is one of r's virtual bases (its hierarchy's), else 0 */
static int cx_vb_index (struct cs_rec *r, struct cs_rec *v)
{
  int i;
  if (!v) return 0;
  for (i = 0; i < r->nvb; i++) if (r->vb[i] == v) return 1;
  return 0;
}
/* (Q22 (b)) the virtual base v's subobject of the object at th (an address of r): r's own base, else through the base
   that has it */
static struct cs_ex *cx_vb_sub (struct cs_ex *th, struct cs_rec *r, struct cs_rec *v)
{
  int k, arrow = 1;
  for (k = 0; k < r->nbase; k++) if (r->bvirt[k] && r->bases[k] == v) return cx_base_subk (th, 1, r, k);
  th = cx_up_to (th, &arrow, r, v);
  if (!th) cs_fail ("csema: a virtual base not found in its class (Q22 (b))", 0);
  return th;
}
/* the place of the first leaf under n, by its text in the unit's source (a leaf has no mark of its own) */
static long cx_off_in (struct node *n)
{
  while (n && n->count) n = n->kids[0];
  if (n && n->text >= T->src && n->text < T->src + T->srcn) return n->text - T->src + 1;
  return 0;
}
/* an expression statement of e, at the place off (its line's) */
static struct cs_st *cx_st_of (struct cs_ex *e, struct node *n, long off)
{
  struct cs_st *s = cs_st_new (S_EXPR, n);
  s->e = cs_ignored (e);
  if (off) s->off = off;
  return s;
}
/* a constructor's first statements: each field built once, in the class's order (Q2): by the constructor's init
   of it, else its default member initializer, else (a class with a constructor) by that constructor without
   arguments; a class field by its constructor called on it (a / F / 1), any other by an assignment (m_fd = fd) */
static int cx_vpass;
static void cx_ctor_inits (struct cs_decl *d, struct cs_st *b)
{
  struct node *ins = d->mdef->kids[2];
  struct cs_field *f = d->cls->first;
  long i = 0;
  while (i < ins->count) {
    struct node *x = ins->kids[i];
    struct cs_field *g = d->cls->first;
    while (g && !(g->name && cs_eqb (g->name, g->nlen, x->kids[0]->text, x->kids[0]->len))) g = g->nxt;
    if (!g && !(d->cls->base && cx_base_k_of (d->cls, cx_names_rec (x->kids[0])) >= 0) && !cx_vb_index (d->cls, cx_names_rec (x->kids[0])))
      cs_fail ("a constructor's init of what is no field and no base of its class (g++: is not a non-static data member or base class)", x->kids[0]);
    i++;
  }
  /* (C++, M2 Q18: the base first, by the constructor its init names (Shape / i), else by its constructor without
     arguments (Shape / .): its call on the base subobject, written without it) */
  /* (M2 Q21: each base in its order; Q22 (batch 3): its virtual bases first, each of its hierarchy's (a base's too, Q22
     (b)) in their order (cs_vb_of), as the most derived class builds them (ttpc's base variant leaves them out), by the
     constructor its own init names, else the one without arguments) */
  {
    int vi;
    for (vi = 0; vi < d->cls->nvb; vi++) {
      struct cs_rec *br = d->cls->vb[vi];
      struct node *in = 0, **a = 0, *v = 0;
      long na = 0;
      i = 0;
      while (i < ins->count) { struct node *x = ins->kids[i]; if (cx_names_rec (x->kids[0]) == br) in = x; i++; }
      if (in) {
        if (!cs_is (in->kids[1], "args")) cs_fail ("not yet: a base's init in braces in a constructor's list", in->kids[0]);
        a = in->kids[1]->kids; na = in->kids[1]->count; v = in->kids[0];
      }
      if (cx_structor_of (br, 2)) {
        struct cs_ex **xs = cx_args_of (a, na), *th = cs_rv (cs_ref (T->fn->thisd)), *bs = cx_vb_sub (th, d->cls, br);
        struct cs_decl *c = cx_pick_ctor (br, xs, na, v ? v : d->mdef, 0);
        bs->bare = 1;
        cs_st_add (b, cx_st_of (cx_call_on (bs, c, xs, na, v ? v : d->mdef), v ? v : d->mdef, in ? cx_off_in (in->kids[0]) : d->off));
      } else if (in && na) cs_fail ("not yet: a base class without a constructor built by values (its fields' init)", in->kids[0]);
    }
  }
  cx_vpass = 1;
  {
  struct cs_field *f0 = f;
  for (; cx_vpass < 2; cx_vpass++) {
  f = f0;
  while (f && f->isbase) {
    struct cs_rec *br = cs_canon (f->t)->rec;
    struct node *in = 0, **a = 0, *v = 0;
    long na = 0;
    int bk = cx_base_k_of (d->cls, br);
    if (d->cls->bvirt[bk] != !cx_vpass) { f = f->nxt; continue; }
    i = 0;
    while (i < ins->count) { struct node *x = ins->kids[i]; if (cx_names_rec (x->kids[0]) == br) in = x; i++; }
    if (in) {
      if (!cs_is (in->kids[1], "args")) cs_fail ("not yet: a base's init in braces in a constructor's list", in->kids[0]);
      a = in->kids[1]->kids; na = in->kids[1]->count; v = in->kids[0];
    }
    if (cx_class_with (f->t, 2)) {
      struct cs_ex **xs = cx_args_of (a, na), *th = cs_rv (cs_ref (T->fn->thisd)), *bs = cx_base_subk (th, 1, d->cls, bk);
      struct cs_decl *c = cx_pick_ctor (br, xs, na, v ? v : d->mdef, 0);
      bs->bare = 1;
      cs_st_add (b, cx_st_of (cx_call_on (bs, c, xs, na, v ? v : d->mdef), v ? v : d->mdef, in ? cx_off_in (in->kids[0]) : d->off));
    } else if (in && na) cs_fail ("not yet: a base class without a constructor built by values (its fields' init)", in->kids[0]);
    f = f->nxt;
  }
  }
  }
  while (f) {
    struct node *in = 0, *nm, *v = 0, **a = 0;
    struct cs_rec *fr = cx_class_with (f->t, 2);
    long na = 0;
    /* (an array field of a class with a constructor: its items are not built yet) */
    if (cx_arr_class (f->t, 2)) cs_fail ("not yet: an array of a class with a constructor or destructor", d->mdef);
    i = 0;
    while (i < ins->count) { struct node *x = ins->kids[i]; if (f->name && cs_eqb (f->name, f->nlen, x->kids[0]->text, x->kids[0]->len)) in = x; i++; }
    if (!f->name || f->anon) {
      if (fr || in) cs_fail ("not yet: an anonymous member of a class with a constructor", d->mdef);
      f = f->nxt;
      continue;
    }
    nm = nd_text (f->name, f->nlen);
    if (in && cs_is (in->kids[1], "args")) { a = in->kids[1]->kids; na = in->kids[1]->count; v = in->kids[0]; }
    else if (in) cs_fail ("not yet: a field's init in braces in a constructor's list", in->kids[0]);
    else if (f->dmi && (cs_is (f->dmi, "{}") || cs_is (f->dmi, "{")) && !fr && !cx_is_ref (f->t)
             && (cs_canon (f->t)->k == TY_STRUCT || cs_canon (f->t)->k == TY_UNION)) {
      /* (Q16's example: Impl impl = { 0 };, a field of an aggregate class by its items: C's compound literal assigned,
         impl / = / (: / Impl / 0)) */
      struct cs_ex *l = cx_this_field (nm), *r = cs_mk1 (E_CLIT, f->t, 1, cs_init_braced (f->t, f->dmi));
      cs_st_add (b, cx_st_of (cs_bin ("=", cs_unqual (l->t), l, r), f->dmi, cx_off_in (f->dmi)));
      f = f->nxt;
      continue;
    }
    else if (f->dmi) {
      if (cs_is (f->dmi, "{}") || cs_is (f->dmi, "{")) cs_fail ("not yet: a default member initializer in braces", f->dmi);
      a = &f->dmi;
      na = 1;
      v = f->dmi;
    }
    if (cx_is_ref (f->t)) {
      /* (a reference field bound to its object: m_r / = / n / & address, the field itself, not what it names) */
      struct cs_ex *l = cx_this_field (nm);
      if (!v || na != 1) cs_fail ("a reference field that its constructor does not bind to one object", v ? v : d->mdef);
      l = l->kid[0];
      if (l->k == E_ICE && l->nk) l = l->kid[0];
      cs_st_add (b, cx_st_of (cs_bin ("=", cs_unqual (f->t), l, cx_bind (f->t, cs_ex_of (a[0]), v)), v, in ? cx_off_in (in->kids[0]) : cx_off_in (v)));
      f = f->nxt;
      continue;
    }
    if (fr) {
      struct cs_ex **xs = cx_args_of (a, na), *y = na == 1 ? xs[0] : 0;
      struct cs_decl *c;
      while (y && y->k == E_PAREN && y->nk) y = y->kid[0];
      /* (a field of a class with no copy members of its own initialized by an object of its class, f (a): C's copy of its
         bytes, f / = / a, as a local's, Q8) */
      if (y && cx_plain_copy (fr) && cs_is_rec (xs[0]->t) && cs_canon (xs[0]->t)->rec == fr && (y->lv || y->xv)) {
        struct cs_ex *l = cx_this_field (nm);
        cx_copy_check (f->t, xs[0], 1, v);
        cs_st_add (b, cx_st_of (cs_bin ("=", cs_unqual (l->t), l, cs_assign_conv (l->t, xs[0])), v, in ? cx_off_in (in->kids[0]) : cx_off_in (v)));
        f = f->nxt;
        continue;
      }
      c = cx_pick_ctor (fr, xs, na, v ? v : d->mdef, !in && f->dmi);
      cs_st_add (b, cx_st_of (cx_call_on (cx_this_field (nm), c, xs, na, v ? v : d->mdef), v ? v : d->mdef, in ? cx_off_in (in->kids[0]) : v ? cx_off_in (v) : d->off));
    } else if (v) {
      struct cs_ex *l = cx_this_field (nm), *r;
      struct node *zero = 0;
      if (na > 1) cs_fail ("a field's init of more than one value", v);
      if (na == 0) {
        if (!cs_is_scalar (f->t)) cs_fail ("not yet: a field's init without a value (value initialization of a struct)", v);
        zero = nd_text ((unsigned char *) "0", 1);
        cx_zinit = 1;
        r = cs_assign_conv (l->t, cs_ex_of (zero));
        cx_zinit = 0;
      } else r = cs_assign_conv (l->t, cs_ex_of (a[0]));
      cs_st_add (b, cx_st_of (cs_bin ("=", cs_unqual (l->t), l, r), v, in ? cx_off_in (in->kids[0]) : cx_off_in (v)));
    }
    f = f->nxt;
  }
}
/* a destructor's last statements: the fields' destructors, in the reverse of the class's order (b / ~F / .) */
static void cx_dtor_fields (struct cs_decl *d, struct cs_st *b)
{
  struct cs_field *f = d->cls->first, *fs[256];
  long n = 0;
  while (f) {
    /* (an array field of a class with a destructor: its items are not destroyed yet) */
    if (!f->isbase && cx_arr_class (f->t, 3)) cs_fail ("not yet: an array of a class with a constructor or destructor", d->mdef);
    if (!f->isbase && cx_class_with (f->t, 3)) {
      if (n == 256) cs_fail ("not yet: more than 256 fields with destructors", d->mdef);
      cx_usable_dtor (cs_canon (f->t)->rec, d->mdef);
      fs[n++] = f;
    }
    f = f->nxt;
  }
  while (n > 0) {
    struct node *nm;
    n--;
    if (!fs[n]->name || fs[n]->anon) cs_fail ("not yet: an anonymous member with a destructor", d->mdef);
    nm = nd_text (fs[n]->name, fs[n]->nlen);
    cs_st_add (b, cx_st_of (cx_call_on (cx_this_field (nm), cx_structor_of (cs_canon (fs[n]->t)->rec, 3), 0, 0, d->mdef), d->mdef, d->off));
  }
  /* (C++, M2 Q18: then the base's destructor, ~Shape / ., on the base subobject written without it; M2 Q21: the
     bases' in the reverse of their order) */
  {
    int bk = d->cls->nbase, vi;
    for (bk = d->cls->nbase; bk > 0; ) {
      bk--;
      if (d->cls->bvirt[bk]) continue;
      if (cx_class_with (d->cls->bfld[bk]->t, 3)) {
        struct cs_ex *th = cs_rv (cs_ref (T->fn->thisd)), *bs = cx_base_subk (th, 1, d->cls, bk);
        cx_usable_dtor (d->cls->bases[bk], d->mdef);
        bs->bare = 1;
        cs_st_add (b, cx_st_of (cx_call_on (bs, cx_structor_of (d->cls->bases[bk], 3), 0, 0, d->mdef), d->mdef, d->off));
      }
    }
    /* (Q22, batch 3: the virtual bases' last, each of its hierarchy's (Q22 (b)), in the reverse of their order; ttpc's base
       variant leaves them out) */
    for (vi = d->cls->nvb; vi > 0; ) {
      struct cs_rec *br = d->cls->vb[--vi];
      if (cx_structor_of (br, 3)) {
        struct cs_ex *th = cs_rv (cs_ref (T->fn->thisd)), *bs = cx_vb_sub (th, d->cls, br);
        bs->bare = 1;
        cs_st_add (b, cx_st_of (cx_call_on (bs, cx_structor_of (br, 3), 0, 0, d->mdef), d->mdef, d->off));
      }
    }
  }
}
/* the arguments a (na) converted to the constructor c's parameters' types, into x (room for na) */
static struct cs_ex **cx_ctor_args (struct cs_decl *c, struct cs_ex **a, long *pna, struct node *where)
{
  struct cs_ty *ft = cs_canon (c->t);
  long i = 0, na = cx_dflt_fill (c, &a, *pna, where);
  struct cs_ex **x = alloc ((na + 1) * sizeof (struct cs_ex *));
  if (na != ft->np) cs_fail ("a constructor's arguments not one for each parameter", where);
  while (i < na) { x[i] = cs_param_conv (ft->ps[i], a[i]); i++; }
  *pna = na;
  return x;
}
/* 1 if e is a method's call on an object that is no name, field or element (o / * pointer, *this, a call's value): a
   declaration's value ttpc does not take yet (gap 6a: x: / W / (: / o * pointer . g .) reads as a brace list) */
static int cx_mcall_odd (struct cs_ex *e)
{
  struct cs_ex *f, *o;
  while (e->k == E_PAREN && e->nk) e = e->kid[0];
  if (e->k != E_CALL || !e->nk) return 0;
  f = e->kid[0];
  while ((f->k == E_ICE || f->k == E_PAREN) && f->nk) f = f->kid[0];
  if (f->k != E_MEM || !f->d || !f->d->cls || f->bare || !f->nk) return 0;
  o = f->kid[0];
  while ((o->k == E_ICE || o->k == E_PAREN) && o->nk) o = o->kid[0];
  return !(o->k == E_REF || o->k == E_MEM || o->k == E_IDX);
}
/* a variable d of a class with a constructor or a destructor (Q2): F f (3) and F h = 4 run F's constructor
   with those arguments, G g the one without (written f: / F / 3, g: / G: ttpc calls it, and the destructor) */
static struct cs_ex *cx_decl_ctor (struct cs_decl *d, struct node *init, struct node *cargs, struct node *where, int at)
{
  struct cs_rec *r = cx_class_with (d->t, 0);
  struct cs_decl *c = cx_structor_of (r, 2);
  struct node **a = 0;
  struct cs_ex *first = 0, **xs;
  long na = 0, i = 0;
  if (d->sc == SC_STATIC && at != 0) cs_fail ("not yet: a static local of a class with a constructor or destructor", where);
  /* (Q15: its destructor, where it is made) */
  if (d->sc != SC_EXTERN) cx_acc_dtor (d->t, where);
  /* (M2 Q20: no object of an abstract class) */
  if (d->sc != SC_EXTERN) cx_abs_check (d->t, 0, d->name, d->nlen, where);
  if (d->tls) cs_fail ("not yet: a thread-local object of a class with a constructor or destructor", where);
  if (cargs) {
    a = cargs->kids;
    na = cargs->count;
    if (na == 1) {
      /* (Buf b (a): as Buf b = a, a class with no copy members its bytes' copy, Q8) */
      first = cs_ex_of (a[0]);
      if (cs_is_rec (first->t) && cs_canon (first->t)->rec == r && (first->lv || first->xv) && cx_plain_copy (r)) {
        cx_copy_check (d->t, first, 1, where);
        if (at == 0 || d->sc == SC_STATIC) cs_fail ("not yet: a global or static object of a class with a constructor or destructor initialized by a copy", where);
        return first;
      }

    }
  }
  else if (init) {
    if (cs_is (init, "{}") || cs_is (init, "{")) cs_fail ("not yet: an object of a class with a constructor initialized in braces", where);
    first = cx_auto_pre ? cx_auto_pre : cs_ex_of (init);
    cx_auto_pre = 0;
    if (cs_is_rec (first->t) && cs_canon (first->t)->rec == r) {
      /* (a call's class result or a class value: the object itself, C++17's, written with C's declared-with-value form,
         c: / V struct prog / (a / operator+ / b): no constructor runs, the destructor at exit as any (the user, 2026-12-12)) */
      struct cs_ex *x = first;
      while (x->k == E_PAREN && x->nk) x = x->kid[0];
      if (x->k != E_CALL && x->k != E_CONSTRUCT) {
        /* (Q8, the user's 1: a copy from an object, or a move from one cast to its class's &&, is the call of the class's
           copy or move constructor, b / Buf const Buf & reference / a & address; a class with none of its own, nor in
           its fields, keeps C's copy of its bytes, y: / Num / x) */
        if (!cx_plain_copy (r)) {
          goto ctor;
        }
        if (!x->lv && !x->xv) cs_fail ("not yet: an object of a class with a constructor or destructor initialized by that value", where);
        cx_copy_check (d->t, x, 1, where);
        if (at == 0 || d->sc == SC_STATIC) cs_fail ("not yet: a global or static object of a class with a constructor or destructor initialized by a copy", where);
        return first;
      }
      if (at == 0 || d->sc == SC_STATIC) cs_fail ("not yet: a global or static object initialized by a call's class result or a class value", where);
      if (cx_mcall_odd (x)) cs_fail ("not yet: a local declared with the class result of a method called on what is no name, field or element (o.g () of a reference, (*this).g ())", where);
      return first;
    }
    if (cs_is_rec (first->t)) {
      /* (Q7: a value of another class, by its conversion operator to this one: a call's class result as above; or by
         a constructor of this class that takes it, below) */
      struct cx_uconv u;
      cx_user_find (first, cx_arg_type (first), d->t, 0, &u);
      if (u.amb) cs_fail ("a conversion that is ambiguous (two constructors or conversion operators take the value equally well)", where);
      if (u.f && !u.byctor) {
        if (at == 0 || d->sc == SC_STATIC) cs_fail ("not yet: a global or static object initialized by a call's class result or a class value", where);
        {
          struct cs_ex *v = cx_user_conv (d->t, first, 0, where);
          if (cx_mcall_odd (v)) cs_fail ("not yet: a local declared with the class result of a method called on what is no name, field or element (o.g () of a reference, (*this).g ())", where);
          return v;
        }
      }
    }
  ctor:
    a = &init;
    na = 1;
  }
  if (!c) {
    if (na) cs_fail ("an object of a class without a constructor given arguments", where);
    return 0;
  }
  xs = alloc ((na + 1) * sizeof (struct cs_ex *));
  while (i < na) { xs[i] = i == 0 && first ? first : cs_ex_of (a[i]); i++; }
  c = cx_pick_ctor (r, xs, na, where, init != 0);
  /* (a global's constructor is ttpc's to call: of overloaded ones the variant stands where the type is, g: / Fd int / 5,
     the user's choice of 2026-12-14; cl_decl, ttpc's cxxgvar.pl) */
  d->ctor = c;
  d->cargs = cx_ctor_args (c, xs, &na, where);
  d->ncargs = na;
  return 0;
}
/* T (args): of a class with a constructor a temporary it builds (F (fd), Q2's value form F / fd); of another
   type its functional cast, (T) x as C has it */
static struct cs_ex *cx_construct (struct node *n)
{
  struct cs_ty *t = cs_type_in_ex (n->kids[0]);
  struct node *args = n->kids[1];
  struct cs_rec *r = cx_class_with (t, 0);
  struct cs_ex *e;
  /* (M2 Q20: no object of an abstract class) */
  cx_abs_check (t, 3, 0, 0, n);
  if (!r) {
    struct node *c;
    /* (T () of a class without a constructor: its temporary value-initialized, C's compound literal (T) {}, all zero:
       del () (p), a call of the temporary's operator (), gdb's tui) */
    if (cs_is_rec (t) && args->count == 0) { c = nd ("compound literal"); nd_add (c, n->kids[0]); nd_add (c, nd ("{}")); return cs_ex_of (c); }
    if (cs_is_rec (t)) cs_fail ("not yet: T (args) of a class without a constructor", n);
    if (args->count != 1) cs_fail ("not yet: T (args) of a scalar type but with one argument", n);
    c = nd ("cast");
    nd_add (c, n->kids[0]);
    nd_add (c, args->kids[0]);
    return cs_cast (c);
  }
  if (!cx_structor_of (r, 2)) cs_fail ("T (args) of a class without a constructor", n);
  {
    struct cs_ex **xs = cx_args_of (args->kids, args->count);
    struct cs_decl *c = cx_pick_ctor (r, xs, args->count, n, 0);
    /* (the class value form names the constructor: the class's name, or of overloaded ones the variant's, Fd int / 5, the
       user's choice of 2026-12-13; ttpc's cxxvlit.pl) */
    e = cs_mk (E_CONSTRUCT, cs_unqual (t), 0);
    long nx = args->count;
    e->d = c;
    e->kid = cx_ctor_args (e->d, xs, &nx, n);
    e->nk = nx;
    e->room = nx + 1;
  }
  e->src = n;
  cx_acc_dtor (t, n);
  return e;
}
/* ---- C++ (Q11, the user's (b) of 2026-12-17, and "b b b" for the class casts): a cast by name keeps its name as a word where
   C's cast stands, static cast, const cast, reinterpret cast, holding the type run: i: / int / static cast / int / : / d.
   It makes what C's cast (T) v makes (cs_cast_v); the expression it gives carries the name (ncast, ncty) and cl writes the
   word: in cast's place where C's cast is written (a conversion operator's call inside, 2b), else before the value: a class
   value (static cast / Fd, then Fd / 7: 1b), a move's binding (static cast / Buf / && moved, then a / & address: 3b). ttpc
   takes the word as cast and drops it where it is no C conversion (cxxcast.pl). csema checks each name's rules as g++
   does (only what it allows: g++ stops on the others); dynamic_cast is not yet (cparse) ---- */
/* the type a pointer of t points to (an array's element, a function's own type), else 0 */
static struct cs_ty *cx_nc_to (struct cs_ty *t)
{
  struct cs_ty *c = cs_canon (t);
  if (c->k == TY_PTR && !c->ref) return c->to;
  if (c->k == TY_ARRAY) return c->to;
  if (c->k == TY_FUNC) return t;
  return 0;
}
/* C++ (Q23): dynamic_cast<T> (x), checked as g++ checks it: T an address of a complete class or void *, or a reference to a
   complete class; up to a base, or to its own class, the conversion itself (static_cast's); else x's class dynamic, the
   node E_DYNCAST, which checks when the program runs (0, or std::bad_cast of a reference, where the object is none) */
int cs_rtti_used;
/* (Q23) the class r and its bases want a type_info (a base's is its class's __base_info's) */
static void cx_ti_want (struct cs_rec *r)
{
  int k = 0;
  if (!r || r->tiwant) return;
  r->tiwant = 1;
  while (k < r->nbase) { cx_ti_want (r->bases[k]); k++; }
}
static struct cs_ex *cx_dynamic_cast (struct node *n, struct cs_ty *t, struct cs_ex *v)
{
  struct cs_ty *ct = cs_canon (t), *tto, *vto;
  struct cs_rec *tr = 0, *vr;
  struct cs_ex *e;
  int ref;
  if (ct->k != TY_PTR) cs_fail ("dynamic_cast to what is no address nor reference (g++: target is not pointer or reference)", n);
  if (ct->ref == 2) cs_fail ("not yet: dynamic_cast to an rvalue reference", n);
  ref = ct->ref == 1;
  tto = ct->to;
  if (ref) {
    vto = v->t;
    if (cs_canon (vto)->k == TY_PTR && cs_canon (vto)->ref) vto = cs_canon (vto)->to;
    if (!v->lv) cs_fail ("dynamic_cast to a reference of what is no object (g++: source is not an lvalue)", n);
  } else {
    struct cs_ty *vt;
    v = cs_rv (v);
    vt = cs_canon (v->t);
    if (vt->k != TY_PTR || vt->ref) cs_fail ("dynamic_cast to an address of what is no address (g++: source is not a pointer)", n);
    vto = vt->to;
  }
  if (!cs_is_rec (vto) || !cs_canon (vto)->rec || !cs_canon (vto)->rec->complete) cs_fail ("dynamic_cast of what is no object of a complete class (g++: source is not a pointer to complete class type)", n);
  if (ref || !cs_is_void (tto)) {
    if (!cs_is_rec (tto) || !cs_canon (tto)->rec || !cs_canon (tto)->rec->complete) cs_fail ("dynamic_cast to what is no complete class (g++: target is not pointer or reference to complete type)", n);
    tr = cs_canon (tto)->rec;
  }
  if (cs_quals (vto) & ~cs_quals (tto)) cs_fail ("dynamic_cast takes const or volatile away (g++: casts away qualifiers)", n);
  vr = cs_canon (vto)->rec;
  if (tr && (tr == vr || cx_derives (vr, tr))) {
    if (tr != vr) { if (cx_base_count (vr, tr) > 1) cx_ambiguous_base (vr, tr, n); cx_up_check (vr, tr, n); }
    if (ref) cs_fail ("not yet: dynamic_cast to a reference of its base or its own class (the conversion itself)", n);
    e = cs_cast_v (n, t, v);
    e->ncast = 1;
    e->ncty = t;
    return e;
  }
  if (!vr->dyn) cs_fail ("dynamic_cast of an object of a class that is not dynamic (g++: source type is not polymorphic)", n);
  e = cs_mk (E_DYNCAST, ref ? tto : t, ref);
  cs_rtti_used = 1;
  cx_ti_want (vr);
  cx_ti_want (tr);
  cs_add (e, v);
  e->resty = tr ? tto : 0;
  e->src = n;
  return e;
}
/* C++ (Q23): typeid (T), typeid (x): a const std::type_info lvalue, <typeinfo>'s class (g++: must #include <typeinfo>
   before using typeid); the type's cv and reference left out; of an object of a dynamic class, known when the program
   runs (its vtable's), else the type's own */
static struct cs_ex *cx_typeid (struct node *n)
{
  struct node *a = n->kids[0];
  struct cs_bind *b = cs_lookup_b ((unsigned char *) "std::type_info", 14, 1);
  struct cs_ex *e, *v = 0;
  struct cs_ty *ty;
  if (!b || !b->v || !((struct cs_rec *) b->v)->complete) cs_fail ("typeid without std::type_info (g++: must #include <typeinfo> before using typeid)", n);
  if (cs_is (a, "type") && a->count) ty = cs_type_in_ex (a);
  else { v = cs_ex_of (a); ty = v->t; }
  if (cs_canon (ty)->k == TY_PTR && cs_canon (ty)->ref) ty = cs_canon (ty)->to;
  ty = cs_unqual (ty);
  if (cs_is_rec (ty) && (!cs_canon (ty)->rec || !cs_canon (ty)->rec->complete)) cs_fail ("typeid of an incomplete class (g++: invalid use of incomplete type)", n);
  /* (a type_info of a type that is no class, libsupc++'s __fundamental_type_info and the others: not yet) */
  if (!cs_is_rec (ty)) cs_fail ("not yet: typeid of a type that is no class", n);
  cx_ti_want (cs_canon (ty)->rec);
  e = cs_mk (E_TYPEID, cs_qual (cs_rec_ty (b->v), Q_CONST), 1);
  cs_rtti_used = 1;
  e->resty = ty;
  e->src = n;
  /* (only an object reached through an address or a reference (*p, a reference's object, E_UN *) can be of a class
     derived from its type: a named object, a member or an element is its own class, the type form, typeid (c) typeid /
     cmd_window, as the paper's trees) */
  if (v && v->lv && cs_is_rec (ty) && cs_canon (ty)->rec->dyn) {
    struct cs_ex *x = v;
    while ((x->k == E_PAREN || x->k == E_ICE) && x->nk) x = x->kid[0];
    if (x->k == E_UN && x->name && same (x->name, x->nlen, "*")) { e->op = 1; cs_add (e, v); }
  }
  return e;
}
static struct cs_ex *cx_named_cast (struct node *n)
{
  int nc = cs_is (n, "static cast") ? 1 : cs_is (n, "const cast") ? 2 : cs_is (n, "dynamic cast") ? 4 : 3;
  struct cs_ty *t = cs_type_in_ex (n->kids[0]), *ct = cs_canon (t);
  struct cs_ex *v = cs_ex_of (n->kids[1]), *e;
  struct cs_ty *vt = v->t, *tto = cx_nc_to (t), *vto = vt ? cx_nc_to (vt) : 0;
  if (!vt) cs_fail ("a cast by name of what has no type", n);
  if (nc == 4) return cx_dynamic_cast (n, t, v);
  if (ct->k == TY_PTR && ct->ref && !(nc == 1 && ct->ref == 2 && cs_is_rec (ct->to)))
    cs_fail ("not yet: a cast by name to a reference (but static_cast<T &&> of an object of the class T)", n);
  if (cs_is_rec (t) && cs_is_rec (vt) && cs_same_ty (cs_canon (cs_unqual (t)), cs_canon (cs_unqual (vt))))
    cs_fail ("not yet: a cast by name of a class's object to its own class (a copy, as C's cast of it)", n);
  if (nc == 2) {
    /* (const_cast: only const and volatile, at the first level: the same address) */
    if (!tto || !vto || cs_kind (vt) == TY_FUNC || !cs_same_ty (cs_canon (cs_unqual (tto)), cs_canon (cs_unqual (vto))))
      cs_fail ("const_cast of more than const or volatile (g++: invalid const_cast)", n);
  } else if (nc == 3) {
    /* (reinterpret_cast: the same bits; an address as a number and back, an address as another; no value converted) */
    if (cs_is_flt (t) || cs_is_flt (vt) || cs_is_rec (t) || cs_is_rec (vt) || cs_is_void (t) || (!tto && !vto && !cs_same_ty (cs_canon (cs_unqual (t)), cs_canon (cs_unqual (vt)))))
      cs_fail ("reinterpret_cast of a value (g++: invalid cast)", n);
    if (tto && vto && (cs_quals (vto) & ~cs_quals (tto)))
      cs_fail ("reinterpret_cast takes const or volatile away (g++: casts away qualifiers)", n);
  } else {
    /* (static_cast: what C++ converts implicitly, and back; no address as a number, nor one of another type) */
    if ((tto && !vto && !cs_is_void (t) && !(cs_is_int (vt) && cs_is_npc (v))) || (vto && !tto && !cs_is_void (t) && !cs_is_rec (t) && cs_kind (t) != TY_BOOL))
      cs_fail ("static_cast between an address and a number (g++: invalid static_cast)", n);
    if (tto && vto) {
      if (!cs_is_void (tto) && !cs_is_void (vto) && !cs_same_ty (cs_canon (cs_unqual (tto)), cs_canon (cs_unqual (vto)))) {
        /* (M2 Q21: an address of a class to one of its base's, or back down: ttpc adds or takes the base's offset) */
        struct cs_rec *tr = cs_is_rec (tto) ? cs_canon (tto)->rec : 0, *vr = cs_is_rec (vto) ? cs_canon (vto)->rec : 0;
        if (T->cxx && tr && vr && (cx_derives (tr, vr) || cx_derives (vr, tr))) {
          struct cs_rec *lo = cx_derives (tr, vr) ? tr : vr, *hi = lo == tr ? vr : tr;
          if (cx_base_count (lo, hi) > 1) cx_ambiguous_base (lo, hi, n);
          /* (Q22, batch 3: not down from a virtual base, as g++) */
          if (lo == tr && cx_via_vbase (lo, hi)) cs_fail ("a conversion down from a virtual base (g++: because the base is virtual)", n);
          cx_up_check (lo, hi, n);
        } else cs_fail ("not yet: static_cast between addresses of other types (class hierarchies, question 16; else g++: invalid static_cast)", n);
      }
      if (cs_quals (vto) & ~cs_quals (tto)) cs_fail ("static_cast takes const or volatile away (g++: invalid static_cast)", n);
    }
  }
  /* (M2 Q21: reinterpret_cast between addresses of a class and its base: the same bits, through void *, as ttpc
     converts an address of a class to one of a base or back with the base's offset) */
  if (nc == 3 && T->cxx && tto && vto && cs_is_rec (tto) && cs_is_rec (vto) && cs_canon (tto)->rec && cs_canon (vto)->rec
      && (cx_derives (cs_canon (tto)->rec, cs_canon (vto)->rec) || cx_derives (cs_canon (vto)->rec, cs_canon (tto)->rec)))
    v = cs_cast_v (n, cs_quals (vto) & Q_CONST ? T->cvptr : T->vptr, v);
  e = cs_cast_v (n, t, v);
  e->ncast = nc;
  e->ncty = t;
  return e;
}
/* ---- C++ (Q10, the user's "b" of 2026-12-16): new and delete have words of their own, ttpc makes the calls: new / Buf int
   / 7 (a class value: its constructor's variant and arguments), new / int / 5, new / int (no value), new array / Buf /
   3 / items (class values; fewer: C's rest), new in / place / Buf int / 9 (built at place, nothing allocated), delete /
   b, delete array / a. csema checks them as g++ does and keeps the operator functions, constructors and destructor
   they call in the tree (ttpc names them again); a class's own operator new or delete: not yet (asked) ---- */
/* the global operator function of the name p (n bytes), as the unit sees it (the C++ prelude's: csema_main.c) */
static struct cs_decl *cx_global_op (char *p, struct node *where)
{
  struct cs_decl *d = cs_nlook ((unsigned char *) p, cstrlen (p), 0);
  if (!d || d->k != DK_FUNC) cs_fail ("no global operator function of new or delete", where);
  while (d && !(d->k == DK_FUNC && cx_usual_op (d))) d = d->prev;
  if (!d) cs_fail ("no global operator function of new or delete of one parameter", where);
  return d->ualias ? d->ualias : d;
}
/* a class's own operator function of the name p (its kind k: 1 new, 2 delete, 3 new[], 4 delete[]), or 0 */
static struct cs_decl *cx_own_op (struct cs_ty *t, char *p, struct node *where)
{
  struct cs_ty *c = cs_canon (t);
  if ((c->k != TY_STRUCT && c->k != TY_UNION) || !c->rec) return 0;
  return c->rec->ops[cx_newdel_name ((unsigned char *) p, cstrlen (p)) - 1];
}
/* (Q10, the user's (a) of 2026-12-16) a member operator new, delete, new[] or delete[] of r (m a member's node): a
   function of the page named by the class's full name, S::operator new, no this (static, as C++ makes it); defined
   in the class. 1 if m is one */
static int cx_member_op (struct node *m, struct cs_rec *r)
{
  struct node *dd;
  int k;
  if (!(cs_is (m, "fun def") || cs_is (m, "decl")) || m->count < 2) return 0;
  dd = cs_is (m, "decl") ? m->kids[1] : m->kids[1];
  while (dd->count && !cs_is (dd, "::")) dd = dd->kids[0];
  if (dd->count || !(k = cx_newdel_name (dd->text, dd->len))) return 0;
  if (cs_is (m, "decl")) cs_fail ("not yet: a class's own operator new or delete declared in it and defined outside it", m);
  if (r->acc) cs_fail ("not yet: a class's own operator new or delete that is not public (question 15)", m);
  {
    struct cs_nsp *fake = alloc (sizeof (struct cs_nsp));
    struct cs_rec *sr = T->currec;
    struct cs_nsp *sns = T->nsp;
    long fl;
    unsigned char *full;
    struct cs_decl *d;
    fake->full = r->tag;
    fake->flen = r->tlen;
    fake->up = r->nsp ? r->nsp : T->nsglob;
    T->currec = 0;
    T->dforce = fake;
    cs_fundef (m);
    T->dforce = 0;
    T->currec = sr;
    T->nsp = sns;
    full = cs_nscat (fake, dd->text, dd->len, &fl);
    d = cs_lookup (full, fl, 0);
    if (d->k != DK_FUNC || !cx_usual_op (d)) cs_fail ("not yet: a class's own operator new or delete of other parameters than its size or address", m);
    r->ops[k - 1] = d;
  }
  return 1;
}
/* the constructor of r that builds new array's items past its values (ttpc calls it without arguments): one of default
   arguments has none written there, not yet (Q12) */
static void cx_new_rest (struct cs_rec *r, struct node *where)
{
  struct cs_decl *c = cx_pick_ctor (r, 0, 0, where, 0);
  if (c && cs_canon (c->t)->np) cs_fail ("not yet: new array whose items its class's constructor of default arguments builds (Q12)", where);
}
/* one item of a new: a class's value its constructor builds from the arguments a (na of them), or C's value */
static struct cs_ex *cx_new_item (struct cs_ty *t, struct cs_ex **a, long na, struct node *where)
{
  struct cs_rec *r = cx_class_with (t, 2);
  if (r) {
    struct cs_decl *c;
    struct cs_ex *e;
    /* (a class value of the class itself, new Buf[2] { 1, Buf (2) }: the element itself, C++17's, no copy; a call's class
       result: not yet (new's items are class values, Q10)) */
    if (na == 1 && cs_is_rec (a[0]->t) && cs_canon (a[0]->t)->rec == r) {
      struct cs_ex *x = a[0];
      while (x->k == E_PAREN && x->nk) x = x->kid[0];
      if (x->k == E_CONSTRUCT) return x;
      if (x->k == E_CALL) cs_fail ("not yet: new of a class built by a call's class result", where);
    }
    c = cx_pick_ctor (r, a, na, where, 0);
    e = cs_mk (E_CONSTRUCT, cs_unqual (t), 0);
    e->d = c;
    e->kid = cx_ctor_args (c, a, &na, where);
    e->nk = na;
    e->room = na + 1;
    e->src = where;
    return e;
  }
  /* (a class without a constructor, of one value of the class itself: C++'s copy, the user's (a) of 2027-01-01 09:32,
     new box (g), new box { g }, new box (mk ()): the value right after the type, new / box / g, which ttpc tells from
     the fields' values by its type; of a class derived from it, the base part C++ copies, not yet: csema stops, as
     ttpc would read the derived value as the first field's) */
  if (cs_is_rec (t)) {
    struct cs_ty *xt = na == 1 ? cs_canon (a[0]->t) : 0;
    struct cs_rec *r = cs_canon (t)->rec;
    if (xt && xt->ref) xt = cs_canon (xt->to);
    if (xt && cs_is_rec (xt) && xt->rec == r) return cs_assign_conv (cs_unqual (t), a[0]);
    if (xt && cs_is_rec (xt) && cx_derives (xt->rec, r)) cs_fail ("not yet: new of a class without a constructor, of a value of a class derived from it (its base part)", where);
    cs_fail ("not yet: new of a class without a constructor, with a value", where);
  }
  if (na != 1) cs_fail ("not yet: new of a C type with more than one value", where);
  return cs_assign_conv (cs_unqual (t), a[0]);
}
static struct cs_ex *cx_new (struct node *n)
{
  long i = 0, ni;
  struct node *pl = 0, *ty, *init = 0;
  struct cs_ty *t, *el;
  struct cs_ex *e;
  if (cs_is (n->kids[0], "placement")) { pl = n->kids[0]; i = 1; }
  ty = n->kids[i];
  if (i + 1 < n->count) init = n->kids[i + 1];
  t = cs_type_in_ex (ty);
  /* (M2 Q20: no object of an abstract class) */
  cx_abs_check (t, 2, 0, 0, n);
  e = cs_mk (E_NEW, 0, 0);
  e->src = n;
  if (pl) {
    struct cs_ex *p;
    if (pl->count != 1) cs_fail ("not yet: new with placement arguments but one address (question 10)", n);
    p = cs_rv (cs_ex_of (pl->kids[0]));
    if (!cs_is_ptr (p->t)) cs_fail ("not yet: new with a placement argument that is no address (question 10)", n);
    if (cs_canon (t)->k == TY_ARRAY) cs_fail ("not yet: new in of an array (question 10)", n);
    e->op = 2;
    cs_add (e, p);
  }
  if (cs_canon (t)->k == TY_ARRAY) {
    struct cs_ty *a = cs_canon (t);
    struct cs_ex *cnt;
    el = a->to;
    if (a->n == -2 && a->countx) cnt = a->countx;
    else if (a->n >= 0) {
      char buf[32];
      long long v = a->n;
      int k = 31;
      buf[k] = 0;
      if (!v) buf[--k] = '0';
      while (v) { buf[--k] = '0' + v % 10; v /= 10; }
      cnt = cs_num_lit (nd_text ((unsigned char *) buf + k, 31 - k));
    } else cs_fail ("new of an array without its count", n);
    e->op = 1;
    cs_add (e, cnt);
    cx_acc_dtor (el, n);
    e->d = cx_own_op (el, "operator new[]", n);
    if (!e->d) e->d = cx_global_op ("operator new[]", n);
    if (init && cs_is (init, "{}")) {
      ni = 0;
      if (a->n >= 0 && init->count > a->n) cs_fail ("new array with more items than its count", n);
      while (ni < init->count) {
        struct node *k = init->kids[ni];
        struct cs_ex *x;
        if (cs_is (k, "{}") || cs_is (k, "designated")) cs_fail ("not yet: new array of an item in braces or designated", k);
        x = cs_ex_of (k);
        cs_add (e, cx_new_item (el, &x, 1, k));
        ni++;
      }
      if (cx_class_with (el, 2) && (a->n < 0 || init->count < a->n)) cx_new_rest (cx_class_with (el, 2), n);
    } else if (init) {
      /* (new int[4] (): C's one 0, the rest zero; a class's each by its constructor without parameters) */
      if (init->count) cs_fail ("new array with values in parentheses", n);
      if (!cs_is_rec (el)) { struct cs_ex *z = cs_num_lit (nd_text ((unsigned char *) "0", 1)); cx_zinit = 1; cs_add (e, cs_assign_conv (cs_unqual (el), z)); cx_zinit = 0; }
      else if (cx_class_with (el, 2)) cx_new_rest (cx_class_with (el, 2), n);
    } else if (cx_class_with (el, 2)) cx_new_rest (cx_class_with (el, 2), n);
  } else {
    struct cs_ex **xs = 0;
    long na = 0;
    el = t;
    if (!e->op) { e->d = cx_own_op (el, "operator new", n); if (!e->d) e->d = cx_global_op ("operator new", n); }
    int agg = !cx_class_with (el, 2) && cs_is_rec (el) && init && (cs_is (init, "{}") || !init->count);
    /* (but new T { x } of one x that is itself a T, or of a class derived from T, is C++'s copy of x (CWG 1467), no
       literal: as new T (x); x typed here for its type alone, as decltype's is) */
    if (agg && cs_is (init, "{}") && init->count == 1 && !cs_is (init->kids[0], "{}") && !cs_is (init->kids[0], "designated")) {
      struct cs_ty *xt = cs_canon (cs_ex_of (init->kids[0])->t);
      if (xt->ref) xt = cs_canon (xt->to);
      if (cs_is_rec (xt) && (xt->rec == cs_canon (el)->rec || cx_derives (xt->rec, cs_canon (el)->rec))) agg = 0;
    }
    if (agg) ;
    else if (init && cs_is (init, "()")) { xs = cx_args_of (init->kids, init->count); na = init->count; }
    else if (init) { xs = cx_args_of (init->kids, init->count); na = init->count; }
    /* (new T { items } and new T () of a class without a constructor (an aggregate: new window { h }, gdb's tui): its
       value C's compound literal (T) { items }, stored in the new object as a C type's value is) */
    if (agg) {
      struct node *lit = nd ("compound literal");
      nd_add (lit, ty);
      nd_add (lit, cs_is (init, "{}") ? init : nd ("{}"));
      cs_add (e, cs_assign_conv (cs_unqual (el), cs_ex_of (lit)));
    }
    else if (cx_class_with (el, 2)) cs_add (e, cx_new_item (el, xs, na, n));
    else if (init && !na && !cs_is_rec (el)) { struct cs_ex *z = cs_num_lit (nd_text ((unsigned char *) "0", 1)); cx_zinit = 1; cs_add (e, cs_assign_conv (cs_unqual (el), z)); cx_zinit = 0; }
    else if (na) cs_add (e, cx_new_item (el, xs, na, n));
    else if (init && cs_is_rec (el)) cs_fail ("not yet: new of a class without a constructor, with () or {}", n);
  }
  if (cs_canon (el)->k == TY_VOID || cs_canon (el)->k == TY_FUNC || cs_canon (el)->ref) cs_fail ("new of no object type", n);
  e->resty = el;
  e->t = cs_ptr_to (el);
  return e;
}
static struct cs_ex *cx_delete (struct node *n)
{
  struct cs_ex *e = cs_mk (E_DELETE, cs_basic (TY_VOID), 0), *p = cs_rv (cs_ex_of (n->kids[0]));
  struct cs_ty *pt = cs_canon (p->t);
  int arr = cs_is (n, "delete []");
  if (pt->k != TY_PTR || pt->ref) cs_fail ("delete of no address", n);
  e->op = arr;
  e->resty = pt->to;
  e->d = cx_own_op (pt->to, arr ? "operator delete[]" : "operator delete", n);
  if (!e->d) e->d = cx_global_op (arr ? "operator delete[]" : "operator delete", n);
  if (cs_canon (pt->to)->k == TY_VOID) cs_fail ("not yet: delete of a void * pointer", n);
  cx_acc_dtor (pt->to, n);
  cs_add (e, p);
  e->src = n;
  return e;
}
/* a C++ member of r: a method's definition or declaration (or, later, a constructor or the destructor);
   0 for what cs_member_decl takes (fields) */
static int cx_member (struct node *m, struct cs_rec *r)
{
  struct cs_spec spc;
  struct cs_dinfo dinf;
  struct cs_ty *t;
  if (cs_is (m, "ctor") || cs_is (m, "ctor explicit") || cs_is (m, "ctor constexpr") || cs_is (m, "ctor explicit constexpr") || cs_is (m, "dtor")) { cx_structor (r, m, 0); return 1; }
  if (T->cxx && cx_member_op (m, r)) return 1;
  if (cs_is (m, "fun def")) {
    cs_type_of_specs (m->kids[0], &spc);
    dinf.name = 0; dinf.nlen = 0; dinf.ps = 0; dinf.np = 0; dinf.fn = 0; dinf.kr = 0; dinf.where = 0;
    T->dqual = 0; T->dconst = 0;
    t = cs_declarator (m->kids[1], spc.t, &dinf, &spc);
    cx_method_of (r, &spc, t, &dinf, m, m->kids[1]);
    return 1;
  }
  if (cs_is (m, "decl") && m->count == 2) {
    struct node *id = m->kids[1];
    struct node *dd = id->kids[0];
    /* (a method's declarator under its result's *, & and && too: char *name () const;, operator const char * () const;) */
    for (;;) {
      if (cs_is (dd, "( )") && dd->count) dd = dd->kids[dd->count - 1];
      else if ((cs_is (dd, "*") || cs_is (dd, "&") || cs_is (dd, "&&")) && dd->count) dd = dd->kids[0];
      else break;
    }
    if (cs_is (dd, "()") || cs_is (dd, "() const")) {
      cs_type_of_specs (m->kids[0], &spc);
      dinf.name = 0; dinf.nlen = 0; dinf.ps = 0; dinf.np = 0; dinf.fn = 0; dinf.kr = 0; dinf.where = 0;
      T->dqual = 0; T->dconst = 0;
      t = cs_declarator (id->kids[0], spc.t, &dinf, &spc);
      if (cs_canon (t)->k == TY_FUNC) {
        struct cs_decl *md = cx_method_of (r, &spc, t, &dinf, 0, id);
        long q = 1;
        while (q < id->count) {
          if (cs_is (id->kids[q], "= default")) {
            int k = cx_is_copy_assign (md, r);
            if (!k) cs_fail ("= default of a method that is none C++ makes", id);
            md->mimpl = 2;
            md->mdk = k == 2 ? 4 : 3;
            md->mdwhere = id;
          }
          if (cs_is (id->kids[q], "= delete")) { md->mdel = 1; md->ps = dinf.ps; md->np = dinf.np; }
          /* (M2 Q20 (a): = 0, a pure virtual function: the mark pure; its parameters noted as a deleted one's) */
          if (cs_is (id->kids[q], "= 0")) {
            if (!md->mvirt) cs_fail ("= 0 on a method that is not virtual (g++: initializer specified for non-virtual method)", id);
            md->mpure = 1;
            if (!md->mdef) { md->ps = dinf.ps; md->np = dinf.np; }
          }
          q++;
        }
        return 1;
      }
    }
  }
  return 0;
}
/* ---- C++: the members C++ makes (Q8, the user's 2a of 2026-12-14) and = default (3): written as the class would have
   them, member by member, marked implicit (or default), read as any member (cx_member, cx_method_body); the tree has those
   that something reaches, as g++ emits those used. kind: 0 the constructor without parameters, 1 the copy constructor,
   2 the move constructor, 3 the copy assignment, 4 the move assignment, 5 the destructor ---- */
static struct node *cx_nw (char *w) { return nd_text ((unsigned char *) w, cstrlen (w)); }
/* the specifiers of r's type: struct r (const struct r) */
static struct node *cx_cls_specs (struct cs_rec *r, int cq)
{
  struct node *s = nd ("specs"), *k = nd (r->k == TY_UNION ? "union" : "struct");
  if (cq) nd_add (s, nd ("const"));
  nd_add (k, nd_text (r->tag, r->tlen));
  nd_add (s, k);
  return s;
}
/* the parameter of a copy (const r & other) or of a move (r && other) */
static struct node *cx_other_param (struct cs_rec *r, int mv)
{
  struct node *p = nd ("param"), *d = nd (mv ? "&&" : "&");
  nd_add (p, cx_cls_specs (r, !mv));
  nd_add (d, cx_nw ("other"));
  nd_add (p, d);
  return p;
}
/* other.f, of a move (F &&) other.f where f is of a class */
static struct node *cx_other_field (struct cs_field *f, int mv, struct node *where)
{
  struct node *m = nd ("."), *c, *t, *dd;
  struct cs_ty *ft = cs_canon (f->t);
  nd_add (m, cx_nw ("other"));
  nd_add (m, nd_text (f->name, f->nlen));
  if (!mv || !(ft->k == TY_STRUCT || ft->k == TY_UNION)) return m;
  if (!ft->rec || !ft->rec->tag) cs_fail ("not yet: a member C++ makes that moves a field of a class without a name", where);
  c = nd ("cast");
  t = nd ("type");
  dd = nd ("&&");
  nd_add (t, cx_cls_specs (ft->rec, 0));
  nd_add (dd, cx_nw ("?"));
  nd_add (t, dd);
  nd_add (c, t);
  nd_add (c, m);
  return c;
}
/* other as r's base, of a move (Base &&) other: an implicit member's argument to its base's */
static struct node *cx_other_base (struct cs_rec *br, int mv)
{
  struct node *c, *t, *dd;
  if (!br->tag) cs_fail ("not yet: a member C++ makes of a class whose base has no name", 0);
  if (!mv) return cx_nw ("other");
  c = nd ("cast");
  t = nd ("type");
  dd = nd ("&&");
  nd_add (t, cx_cls_specs (br, 0));
  nd_add (dd, cx_nw ("?"));
  nd_add (t, dd);
  nd_add (c, t);
  nd_add (c, cx_nw ("other"));
  return c;
}
/* the node of r's member of kind, as if written in the class (cx_member reads it) */
static struct node *cx_impl_node (struct cs_rec *r, int kind, struct node *where)
{
  struct node *n, *ps = nd ("()"), *blk = nd ("block");
  struct cs_field *f = r->first;
  if (!r->tag) cs_fail ("not yet: a member C++ makes of a class without a name", where);
  if (kind == 0 || kind == 5) {
    struct node *p = nd ("param"), *sp = nd ("specs");
    nd_add (sp, nd ("void"));
    nd_add (p, sp);
    nd_add (ps, p);
  } else nd_add (ps, cx_other_param (r, kind == 2 || kind == 4));
  /* (each field: copied or moved by name; one without a name, an array or a bit field not yet) */
  if (kind >= 1 && kind <= 4) {
    struct cs_field *g = r->first;
    while (g) {
      if (g->isbase) { g = g->nxt; continue; }
      if (!g->name || g->anon) cs_fail ("not yet: a member C++ makes of a class with an anonymous member", where);
      if (cs_canon (g->t)->k == TY_ARRAY) cs_fail ("not yet: a member C++ makes of a class with an array field", where);
      if (g->width >= 0) cs_fail ("not yet: a member C++ makes of a class with a bit field", where);
      if (kind >= 3 && (cx_is_ref (g->t) || (cs_quals (g->t) & Q_CONST))) cs_fail ("an assignment of a class with a reference or const field (C++ makes none)", where);
      g = g->nxt;
    }
  }
  if (kind <= 2) {
    struct node *in = nd ("inits");
    n = nd ("ctor");
    nd_add (n, nd_text (r->tag, r->tlen));
    nd_add (n, ps);
    /* (Q22 (b): each virtual base of its hierarchy that is no base of its own, by its copy or move constructor too: the
       most derived class builds it) */
    if (kind) {
      int vi, k, own;
      for (vi = 0; vi < r->nvb; vi++) {
        struct node *i = nd ("init"), *a = nd ("args");
        for (own = 0, k = 0; k < r->nbase; k++) if (r->bases[k] == r->vb[vi]) own = 1;
        if (own) continue;
        if (!r->vb[vi]->tag) cs_fail ("not yet: a member C++ makes of a class whose base has no name", where);
        nd_add (i, nd_text (r->vb[vi]->tag, r->vb[vi]->tlen));
        nd_add (a, cx_other_base (r->vb[vi], kind == 2));
        nd_add (i, a);
        nd_add (in, i);
      }
    }
    while (kind && f) {
      struct node *i = nd ("init"), *a = nd ("args");
      /* (M2 Q18: the base first, by its class's copy or move constructor: Shape (other), Shape ((Shape &&) other)) */
      if (f->isbase) {
        struct cs_rec *br = cs_canon (f->t)->rec;
        if (!br->tag) cs_fail ("not yet: a member C++ makes of a class whose base has no name", where);
        nd_add (i, nd_text (br->tag, br->tlen));
        nd_add (a, cx_other_base (br, kind == 2));
        nd_add (i, a);
        nd_add (in, i);
        f = f->nxt;
        continue;
      }
      nd_add (i, nd_text (f->name, f->nlen));
      nd_add (a, cx_other_field (f, kind == 2, where));
      nd_add (i, a);
      nd_add (in, i);
      f = f->nxt;
    }
    nd_add (n, in);
    nd_add (n, blk);
    return n;
  }
  if (kind == 5) {
    struct node *t = nd ("~");
    n = nd ("dtor");
    nd_add (t, nd_text (r->tag, r->tlen));
    nd_add (n, t);
    nd_add (n, ps);
    nd_add (n, blk);
    return n;
  }
  {
    struct node *rf = nd ("&"), *fd = nd ("()"), *ret = nd ("return"), *st = nd ("*");
    long i = 0;
    n = nd ("fun def");
    nd_add (n, cx_cls_specs (r, 0));
    nd_add (fd, cx_nw ("operator="));
    while (i < ps->count) { nd_add (fd, ps->kids[i]); i++; }
    nd_add (rf, fd);
    nd_add (n, rf);
    while (f) {
      struct node *x = nd ("expr"), *as = nd ("=");
      /* (M2 Q18: the base first, by its class's assignment: Shape::operator= (other)) */
      if (f->isbase) {
        struct node *c = nd ("()"), *q = nd ("::");
        struct cs_rec *br = cs_canon (f->t)->rec;
        if (!br->tag) cs_fail ("not yet: a member C++ makes of a class whose base has no name", where);
        nd_add (q, nd_text (br->tag, br->tlen));
        nd_add (q, cx_nw ("operator="));
        nd_add (c, q);
        nd_add (c, cx_other_base (br, kind == 4));
        nd_add (x, c);
        nd_add (blk, x);
        f = f->nxt;
        continue;
      }
      nd_add (as, nd_text (f->name, f->nlen));
      nd_add (as, cx_other_field (f, kind == 4, where));
      nd_add (x, as);
      nd_add (blk, x);
      f = f->nxt;
    }
    nd_add (st, cx_nw ("this"));
    nd_add (ret, st);
    nd_add (blk, ret);
    nd_add (n, blk);
    return n;
  }
}
/* r's member of kind made (mark 1) or = default (mark 2): read as written, its body read now if r's others are */
/* the member of kind C++ would make for r (0 its constructor without parameters, 5 its destructor), which csema does
   not make yet: declared, not written, a call of it stops (cx_usable) */
static void cx_impl_noty (struct cs_rec *r, int kind)
{
  struct node *m = cx_impl_node (r, kind, 0);
  long n0 = r->nmeth;
  m->kids[m->count - 1] = nd ("= delete");
  cx_member (m, r);
  if (r->nmeth != n0 + 1) cs_fail ("a member C++ makes that the class has already", 0);
  r->meth[n0]->mimpl = 1;
  r->meth[n0]->mnoty = 1;
}
static struct cs_decl *cx_impl_add (struct cs_rec *r, int kind, int mark, struct node *where)
{
  struct node *m = cx_impl_node (r, kind, where);
  long n0 = r->nmeth;
  struct cs_decl *d;
  cx_member (m, r);
  if (r->nmeth != n0 + 1) cs_fail ("a member C++ makes that the class has already", where);
  d = r->meth[n0];
  d->mimpl = mark;
  if (r->mdone && !d->body) cx_method_body (d);
  return d;
}
/* 1 if d is r's copy or move assignment (operator= of an r, r &, const r & or r &&); 2 if a move's */
static int cx_is_copy_assign (struct cs_decl *d, struct cs_rec *r)
{
  struct cs_ty *ft = cs_canon (d->t), *p;
  if (d->mkind != 1 || !cs_eqb (d->name, d->nlen, (unsigned char *) "operator=", 9) || ft->np != 1) return 0;
  p = cs_canon (ft->ps[0]);
  if (p->k == TY_PTR && p->ref) {
    struct cs_ty *q = cs_canon (cs_unqual (p->to));
    return (q->k == TY_STRUCT || q->k == TY_UNION) && q->rec == r ? p->ref : 0;
  }
  p = cs_canon (cs_unqual (p));
  return (p->k == TY_STRUCT || p->k == TY_UNION) && p->rec == r;
}
/* what r declares itself (not made, = default counts): 1 a copy constructor, 2 a move constructor, 4 a copy assignment,
   8 a move assignment, 16 a destructor */
static int cx_user_decl (struct cs_rec *r)
{
  long i = 0;
  int u = 0;
  while (i < r->nmeth) {
    struct cs_decl *d = r->meth[i];
    if (d->mimpl != 1) {
      if (cx_is_copy_ctor (d, r)) {
        struct cs_ty *p = cs_canon (cs_canon (d->t)->ps[0]);
        u |= p->ref == 2 ? 2 : 1;
      }
      if (cx_is_copy_assign (d, r)) u |= cx_is_copy_assign (d, r) == 2 ? 8 : 4;
      if (d->mkind == 3) u |= 16;
    }
    i++;
  }
  return u;
}
/* a copy of an object of r, which has no copy members of its own but its fields' (cx_plain_copy 0): the copy constructor
   and the move constructor C++ makes, where C++ makes them (no copy constructor of r's own; the move constructor where r
   declares no copy or move member nor a destructor) */
static void cx_impl_copies (struct cs_rec *r, struct node *where)
{
  int u = cx_user_decl (r);
  long i = 0;
  while (i < r->nmeth) { if (r->meth[i]->mimpl == 1 && cx_is_copy_ctor (r->meth[i], r)) return; i++; }
  if (u & 3) return;
  if (!(u & 8)) cx_impl_add (r, 1, 1, where);
  if (!(u & (1 | 2 | 4 | 8 | 16))) cx_impl_add (r, 2, 1, where);
}
/* an assignment of an object of r to one of r, which has no copy assignment of its own and a field whose class has an
   operator=: the copy assignment and the move assignment C++ makes (as cx_impl_copies) */
static void cx_impl_assigns (struct cs_rec *r, struct node *where)
{
  int u = cx_user_decl (r);
  long i = 0;
  while (i < r->nmeth) { if (r->meth[i]->mimpl == 1 && cx_is_copy_assign (r->meth[i], r)) return; i++; }
  if (u & (4 | 8) || cx_plain_assign (r)) return;
  if (!(u & 2)) cx_impl_add (r, 3, 1, where);
  if (!(u & (1 | 2 | 4 | 8 | 16))) cx_impl_add (r, 4, 1, where);
}
/* a method's body, read when its class is complete (or where it is defined outside it): this, its
   parameters, then its statements, a name found in the class before outside it (cs_ident) */
static void cx_method_body (struct cs_decl *d)
{
  struct node *n = d->mdef, *body = n->kids[n->count - 1];
  struct cs_decl *th = alloc (sizeof (struct cs_decl)), *sfn = T->fn;
  struct cs_rec *scls = T->cls;
  struct cs_ty *sret = T->fnret, *ct = cs_rec_ty (d->cls);
  struct cs_lab *slab = T->labels, *slc = T->labcount;
  int sauto = T->fnauto, sded = T->fnded;
  struct cs_nsp *sns = T->nsp;
  long m = cs_scope_in (), i = 0;
  /* (Q9: its names looked up in its class's namespace) */
  if (d->cls->nsp) T->nsp = d->cls->nsp;
  /* (Q13: a static method has no this) */
  if (!d->mstatic) {
    th->k = DK_PARAM;
    th->name = (unsigned char *) "this";
    th->nlen = 4;
    th->t = cs_ptr_to (d->mconst ? cs_qual (ct, Q_CONST) : ct);
    cs_bind (th->name, th->nlen, 0, th);
    d->thisd = th;
  }
  while (i < d->np) {
    struct cs_decl *p = alloc (sizeof (struct cs_decl));
    p->k = DK_PARAM;
    p->name = d->ps[i].name;
    p->nlen = d->ps[i].nlen;
    p->t = d->ps[i].t;
    if (p->name) cs_bind (p->name, p->nlen, 0, p);
    i++;
  }
  d->hasbody = 1;
  T->fn = d;
  T->cls = d->cls;
  T->fnret = cs_unqual (cs_canon (d->t)->to);
  T->fnauto = d->cxauto;
  T->fnded = 0;
  T->labels = 0;
  T->labcount = 0;
  T->depth++;
  if (d->mkind == 2 || d->mkind == 3) {
    /* (a constructor's fields built before its body, a destructor's destroyed after it) */
    struct cs_st *b = cs_st_new (S_BLOCK, body), *in;
    long j = 0;
    if (d->mkind == 2) cx_ctor_inits (d, b);
    in = cx_locals (d, cs_stmt (body));
    while (j < in->nk) { cs_st_add (b, in->kid[j]); j++; }
    if (d->mkind == 3) cx_dtor_fields (d, b);
    d->body = b;
  } else {
    struct cs_st *bs = cs_stmt (body);
    /* (Q17: an auto result no return gives a value: void) */
    if (T->fnauto && !T->fnded) { cs_canon (d->t)->to = cs_basic (TY_VOID); T->fnret = cs_basic (TY_VOID); }
    T->fnauto = 0;
    d->body = cx_locals (d, bs);
  }
  T->fnauto = sauto;
  T->fnded = sded;
  T->depth--;
  T->fn = sfn;
  T->cls = scls;
  T->fnret = sret;
  T->labels = slab;
  T->labcount = slc;
  cs_scope_out (m);
  T->nsp = sns;
  cs_top_add (TOP_FN, d, 0, n, 0);
}
/* 1 if r's member = default of kind (cx_impl_node's) is trivial, as g++ has it: a copy or move constructor of fields
   that copy as C copies, a destructor of fields without one, an assignment of fields without operator= (the
   constructor without parameters is never: it is written) */
/* 1 if c has a constructor a call of no arguments can take (none deleted) */
static int cx_noarg_ctor (struct cs_rec *c)
{
  long i;
  for (i = 0; i < c->nmeth; i++) if (c->meth[i]->mkind == 2 && (!c->meth[i]->mdel || c->meth[i]->mnoty) && cx_nreq (c->meth[i]) == 0) return 1;
  return 0;
}
/* 1 if the constructor without parameters (kind 2) or the destructor (3) C++ would make for r is not made yet: a field
   that is an array of a class with one, or a base or field whose own is not made yet */
static int cx_noty_impl (struct cs_rec *r, int kind)
{
  struct cs_field *f;
  for (f = r->first; f; f = f->nxt) {
    struct cs_rec *c;
    long i;
    if (kind == 2 && f->dmi) continue;
    if (cx_arr_class (f->t, kind)) return 1;
    c = cx_class_with (f->t, kind);
    if (c) for (i = 0; i < c->nmeth; i++) if (c->meth[i]->mnoty && c->meth[i]->mkind == kind) return 1;
  }
  return 0;
}
/* 1 if the constructor without parameters C++ would make for r is deleted: a base, virtual base or field (without a
   default member initializer) of a class with constructors, none of which takes no arguments */
static int cx_dflt_blocked (struct cs_rec *r)
{
  struct cs_field *f;
  long k;
  for (f = r->first; f; f = f->nxt) {
    struct cs_rec *c;
    if (f->dmi) continue;
    c = cx_class_with (f->t, 2);
    if (!c) c = cx_arr_class (f->t, 2);
    if (c && !cx_noarg_ctor (c)) return 1;
  }
  for (k = 0; k < r->nvb; k++) if (cx_structor_of (r->vb[k], 2) && !cx_noarg_ctor (r->vb[k])) return 1;
  return 0;
}
static int cx_default_trivial (struct cs_rec *r, int kind)
{
  struct cs_field *f = r->first;
  if (kind == 3 || kind == 4) return cx_plain_assign (r);
  if (kind == 0) return 0;
  if (r->dyn && kind != 5) return 0;
  /* (M2 Q20: a virtual destructor is never trivial) */
  if (kind == 5 && cx_structor_of (r, 3) && cx_structor_of (r, 3)->mvirt) return 0;
  /* (M2 Q21: any base's) */
  if (kind == 5) { int bk = 0; while (bk < r->nbase) { struct cs_decl *bd = cx_structor_of (r->bases[bk++], 3); if (bd && bd->mvirt) return 0; } }
  while (f) {
    struct cs_ty *c = cs_canon (f->t);
    while (c->k == TY_ARRAY) c = cs_canon (c->to);
    if ((c->k == TY_STRUCT || c->k == TY_UNION) && c->rec) {
      if (kind == 5 && cx_structor_of (c->rec, 3)) return 0;
      if ((kind == 1 || kind == 2) && !cx_plain_copy (c->rec)) return 0;
    }
    f = f->nxt;
  }
  return 1;
}
/* the class is complete: its members = default (the user's answer of 2026-12-14: one that is trivial is not written,
   the class copies its bytes, is destroyed with nothing, as g++ has it; another is written as C++ would make it, marked
   default), then the bodies of the methods defined in it */
static void cx_class_done (struct cs_rec *r)
{
  long i = 0;
  struct cs_field *f = r->first;
  int u = cx_user_decl (r);
  /* (Q15: what C++ makes now is public) */
  r->acc = 0;
  if (u & (2 | 8)) r->delcopy = (u & 1 ? 0 : 1) | (u & 4 ? 0 : 2);
  while (i < r->nmeth) {
    struct cs_decl *d = r->meth[i];
    if (d->mimpl == 2 && d->mdwhere) {
      struct node *w = d->mdwhere;
      d->mdwhere = 0;
      if (cx_default_trivial (r, d->mdk)) {
        long j = i;
        while (j + 1 < r->nmeth) { r->meth[j] = r->meth[j + 1]; j++; }
        r->nmeth--;
        continue;
      }
      if (d->mdk == 3 || d->mdk == 4) cx_member (cx_impl_node (r, d->mdk, w), r);
      else cx_structor (r, cx_impl_node (r, d->mdk, w), 0);
    }
    i++;
  }
  i = 0;
  /* (what C++ would make implicitly is question 8's: the constructor a field needs built, the destructor a
     field needs destroyed) */
  {
    int need = 0;
    while (f) {
      if (!cx_structor_of (r, 2) && cx_is_ref (f->t)) cs_fail ("not yet: a reference field in a class without a constructor", 0);
      if (f->dmi || cx_class_with (f->t, 2) || cx_arr_class (f->t, 2)) need |= 1;
      if (cx_class_with (f->t, 3) || cx_arr_class (f->t, 3)) need |= 2;
      f = f->nxt;
    }
    /* (Q8's 2a: the constructor without parameters C++ makes where the class has no constructor and a field needs one
       built, its default member initializer or its class's constructor; the destructor where a field needs one) */
    /* (M2 Q19: a dynamic class's constructor stores its vptr) */
    if (r->dyn) need |= 1;
    if ((need & 1) && !cx_structor_of (r, 2)) {
      /* (C++: the one C++ makes is deleted where a base or field has no constructor without arguments to build it by
         (or a deleted one): a = delete of its own, not written in the tree (cl_record_node), which a use of it stops on,
         as g++ does; before, csema stopped on the class itself) */
      if (cx_dflt_blocked (r)) {
        struct node *m = cx_impl_node (r, 0, 0);
        long n0 = r->nmeth;
        m->kids[m->count - 1] = nd ("= delete");
        cx_member (m, r);
        if (r->nmeth != n0 + 1) cs_fail ("a member C++ makes that the class has already", 0);
        r->meth[n0]->mimpl = 1;
      } else if (cx_noty_impl (r, 2)) cx_impl_noty (r, 0);
      else cx_impl_add (r, 0, 1, 0);
    }
    if ((need & 2) && !cx_structor_of (r, 3)) { if (cx_noty_impl (r, 3)) cx_impl_noty (r, 5); else cx_impl_add (r, 5, 1, 0); }
  }
  while (i < r->nmeth) {
    struct cs_decl *d = r->meth[i];
    if (d->mdef && !d->body && !cx_lazy (d)) cx_method_body (d);
    i++;
  }
  r->mdone = 1;
  /* (Q23: a dynamic class's type_info, and its bases', where the program has dynamic cast or typeid) */
  if (r->dyn) cx_ti_want (r);
  /* (Q15: its friend functions defined in it) */
  cx_friend_defs (r);
}
/* a method defined outside its class: void S::add (int k) { ... }; 1 if n is one */
static int cx_outside_def (struct node *n)
{
  struct cs_spec spc;
  struct cs_dinfo dinf;
  struct cs_ty *t;
  struct cs_rec *r;
  struct cs_decl *d;
  struct node *q;
  if (!cs_is (n, "fun def")) return 0;
  q = n->kids[1];
  while (q->count && !cs_is (q, "::")) q = q->kids[0];
  if (!cs_is (q, "::")) return 0;
  /* (Q9: io::put, a namespace's function, is no method; io::Buf::size is io::Buf's) */
  {
    struct cs_nsp *qs;
    cs_qual_split (q, &qs, &r);
    if (!r) return 0;
  }
  cs_type_of_specs (n->kids[0], &spc);
  dinf.name = 0; dinf.nlen = 0; dinf.ps = 0; dinf.np = 0; dinf.fn = 0; dinf.kr = 0; dinf.where = 0;
  T->dqual = 0; T->dconst = 0;
  t = cs_declarator (n->kids[1], spc.t, &dinf, &spc);
  T->dns = 0;
  if (!r || !r->complete) cs_fail ("a method of no class", q->kids[0]);
  cx_conv_canon (&dinf, t, q);
  if (!cx_find_sig (r, dinf.name, dinf.nlen, 1, t, T->dconst)) cs_fail ("a method its class does not declare", q->kids[q->count - 1]);
  d = cx_method_of (r, &spc, t, &dinf, n, q);
  /* (M3 step 3: an instance's method, made where it is used, with the definition's parameters) */
  if (T->inst_defr == r && cx_lazy (d)) { d->mtparams = T->inst_defp; return 1; }
  cx_method_body (d);
  return 1;
}
/* a method named on an object: an E_MEM of the method's function type, its d the method */
static struct cs_ex *cx_method_ref (struct cs_ex *b, int arrow, struct cs_rec *r, struct node *nm)
{
  struct cs_decl *d = cx_find_meth (r, nm->text, nm->len, 1);
  struct cs_ex *m;
  /* (M2 Q24: a name a using-declaration of r brings: the base's functions of it, beside r's own) */
  struct cx_using *u = cx_using_of (r, nm->text, nm->len);
  if (u && !cx_find_meth (u->from, nm->text, nm->len, 1)) u = 0;
  if (!d && u) d = cx_find_meth (u->from, nm->text, nm->len, 1);
  /* (Q10: q->~Buf (), the destructor called by hand: as csema writes a destructor's call) */
  if (!d && nm->len > 1 && nm->text[0] == '~') {
    long k = r->tlen;
    while (k > 0 && r->tag[k - 1] != ':') k--;
    if (!cs_eqb (nm->text + 1, nm->len - 1, r->tag + k, r->tlen - k)) cs_fail ("a destructor's name that is not its class's", nm);
    d = cx_structor_of (r, 3);
    if (!d) cs_fail ("not yet: a destructor called by hand of a class without one", nm);
  }
  if (!d) return 0;
  m = cs_mk1 (E_MEM, d->t, 0, b);
  m->name = d->name;
  m->nlen = d->nlen;
  m->d = d;
  m->arrow = arrow;
  m->usg = u;
  return m;
}
/* ---- C++: static members (Q13, the user's (b) of 2026-12-17): under the struct, marked static; a static data member
   among the fields with its value (its definition outside the class moved in), a variable of the page named by its
   class (Pool::count: its declaration's name is that full name, as Q10's operator new's), a static method a method
   without this; named alone inside its class's methods (bare), by its full name elsewhere; a.left () is Pool::left
   (a not passed) ---- */
/* the namespace a class's static members are named in: the class's full name, as Q10's */
static struct cs_nsp *cx_cls_ns (struct cs_rec *r)
{
  struct cs_nsp *f = alloc (sizeof (struct cs_nsp));
  f->full = r->tag;
  f->flen = r->tlen;
  f->up = r->nsp ? r->nsp : T->nsglob;
  return f;
}
/* r's static data member of the own name p, or 0 */
static struct cs_decl *cx_find_sdat (struct cs_rec *r, unsigned char *p, long n)
{
  long i = 0;
  while (r && i < r->nsdat) {
    struct cs_decl *d = r->sdat[i];
    if (cs_eqb (d->name + r->tlen + 2, d->nlen - r->tlen - 2, p, n)) return d;
    i++;
  }
  return 0;
}
/* a declarator's name (S::name's own) */
static struct node *cx_dname (struct node *d)
{
  for (;;) {
    if (d->count == 0) return d;
    if (cs_is (d, "::")) d = d->kids[d->count - 1];
    else if (cs_is (d, "( )")) d = d->kids[d->count - 1];
    else d = d->kids[0];
  }
}
/* the static data member of r that the declarator id declares (in its class: inclass 1) or defines (outside it:
   int Pool::count = 0;): declared as a variable of the page of its full name, its value read with its class's names */
static void cx_sdat (struct cs_rec *r, struct cs_spec *spc, struct node *id, int inclass)
{
  struct cs_spec s2 = *spc;
  struct cs_nsp *sns = T->nsp, *ns = cx_cls_ns (r);
  struct cs_rec *scls = T->cls, *scur = T->currec;
  struct node *nm = cx_dname (id->kids[0]);
  struct cs_decl *c = cx_find_sdat (r, nm->text, nm->len), *d;
  unsigned char *full;
  long fl, j = 1, nf = 0;
  int hasinit = 0;
  struct cs_field *f;
  while (j < id->count) { if (cs_is (id->kids[j], "=") || cs_is (id->kids[j], "args")) hasinit = 1; j++; }
  if (!r->tag) cs_fail ("not yet: a static member of a class without a name", id);
  if (r->infn) cs_fail ("not yet: a static member of a class of a function's", id);
  if (inclass) {
    if (c) cs_fail ("a static data member declared twice", id);
    s2.sc = hasinit || s2.inl ? SC_NONE : SC_EXTERN;
  } else {
    if (!c) cs_fail ("a static data member its class does not declare", id);
    if (c->sc != SC_EXTERN) {
      /* (const int Pool::limit;, the definition of one its class gave its value: that one) */
      if (!hasinit) return;
      cs_fail ("a static data member defined twice", id);
    }
    if (c->mstatic == 2) cs_fail ("a static data member defined twice", id);
  }
  T->currec = 0;
  T->dforce = ns;
  T->cls = r;
  if (r->nsp) T->nsp = r->nsp;
  cs_declare (&s2, id, 0);
  T->dforce = 0;
  T->dqual = 0;
  T->cls = scls;
  T->currec = scur;
  T->nsp = sns;
  full = cs_nscat (ns, nm->text, nm->len, &fl);
  d = cs_lookup (full, fl, 0);
  if (!d || d->k != DK_VAR) cs_fail ("not yet: a static data member of that declarator", id);
  d->cls = r;
  d->mstatic = 1;
  /* (Q15: its access, its class's declaration's) */
  d->macc = inclass ? r->acc : c->macc;
  /* (its class's declaration noted defined: 2) */
  if (!inclass) { d->mfpos = c->mfpos; c->mstatic = 2; return; }
  f = r->first;
  while (f) { nf++; f = f->nxt; }
  d->mfpos = nf;
  if (r->nsdat == r->roomsdat) {
    long m = r->roomsdat * 2 + 8, i = 0;
    struct cs_decl **a = alloc (m * sizeof (struct cs_decl *));
    while (i < r->nsdat) { a[i] = r->sdat[i]; i++; }
    r->sdat = a;
    r->roomsdat = m;
  }
  r->sdat[r->nsdat++] = d;
}
/* a member declaration static in its class: its data members (cx_sdat) */
static int cx_static_member (struct node *m, struct cs_rec *r)
{
  struct cs_spec spc;
  long i = 1;
  struct node *dd;
  if (!cs_is (m, "decl") || m->count < 2) return 0;
  /* (a method's declaration, static int left ();, is cx_member's) */
  dd = m->kids[1]->kids[0];
  for (;;) {
    if (cs_is (dd, "( )") && dd->count) dd = dd->kids[dd->count - 1];
    else if ((cs_is (dd, "*") || cs_is (dd, "&") || cs_is (dd, "&&")) && dd->count) dd = dd->kids[0];
    else break;
  }
  if (cs_is (dd, "()") || cs_is (dd, "() const")) return 0;
  cs_type_of_specs (m->kids[0], &spc);
  if (spc.sc != SC_STATIC || spc.istypedef) return 0;
  while (i < m->count) { cx_sdat (r, &spc, m->kids[i], 1); i++; }
  return 1;
}
/* a definition outside its class of a static data member, int Pool::count = 0; (1), else 0 */
static int cx_sdat_outside (struct cs_spec *spc, struct node *id)
{
  struct node *q = id->kids[0];
  struct cs_nsp *qs;
  struct cs_rec *r;
  while (q->count && !cs_is (q, "::")) { if (cs_is (q, "()") || cs_is (q, "() const")) return 0; q = q->kids[0]; }
  if (!cs_is (q, "::") || q->count < 2) return 0;
  cs_qual_split (q, &qs, &r);
  if (!r) return 0;
  if (spc->istypedef) return 0;
  if (spc->sc != SC_NONE) cs_fail ("a static data member's definition outside its class with a storage class", id);
  cx_sdat (r, spc, id, 0);
  return 1;
}
/* 1 if the object o is named by what does nothing else (its value not needed: a static member's object) */
static int cx_plain_obj (struct cs_ex *o)
{
  for (;;) {
    if (o->k == E_REF) return 1;
    if ((o->k == E_PAREN || o->k == E_ICE || o->k == E_MEM || (o->k == E_UN && o->name && same (o->name, o->nlen, "*"))) && o->nk) { o = o->kid[0]; continue; }
    return 0;
  }
}
/* the static member nm of r (its data member, or its static methods: the first, cx_call_pick picks of them), or 0;
   bare where named alone in a method of r's (its own name there) */
static struct cs_ex *cx_static_named (struct cs_rec *r, struct node *nm, int bare)
{
  struct cs_decl *d = cx_find_sdat (r, nm->text, nm->len), *m = 0;
  struct cs_ex *e;
  if (!d) {
    long i = 0, ns = 0, n = 0;
    while (i < r->nmeth) {
      struct cs_decl *x = r->meth[i];
      if (x->mkind == 1 && cs_eqb (x->name, x->nlen, nm->text, nm->len)) { n++; if (x->mstatic) { ns++; if (!m) m = x; } }
      i++;
    }
    if (ns && ns != n) cs_fail ("not yet: overloads of a static method and one that is not", nm);
    if (!ns) return 0;
    d = m;
  }
  /* (Q15: a static data member that is not public; a static method's, of overloads the one a call picks: cx_usable) */
  else cx_acc_check (r, d->macc, nm->text, nm->len, 0, nm);
  e = cs_ref (d);
  if (bare && T->fn && T->fn->cls == r) e->bare = 1;
  return e;
}
/* a static member named on an object, a.count (a's value not needed): the member; 0 if nm is no static data member */
static struct cs_ex *cx_static_on (struct cs_ex *b, struct cs_rec *r, struct node *nm)
{
  struct cs_decl *d = cx_find_sdat (r, nm->text, nm->len);
  if (!d) return 0;
  if (!cx_plain_obj (b)) cs_fail ("not yet: a static member named on an object that is more than a name", nm);
  cx_acc_check (r, d->macc, nm->text, nm->len, 0, nm);
  return cs_ref (d);
}
/* a name inside a method that is a member of its class (no local or parameter has it): this object's
   field or method, written bare; 0 if the class has none of that name */
static struct cs_ex *cx_member_named (struct node *n)
{
  struct cs_field *path[17], *f;
  /* (in a class's body, outside its methods: its static members, the array count of int v[n]) */
  struct cs_rec *r = T->cls ? T->cls : T->currec;
  struct cs_bind *b = cs_lookup_b (n->text, n->len, 0);
  struct cs_ex *th, *e, *x;
  long np = 0;
  struct cs_ex *o;
  int arrow = 1, nohop = 0;
  if (!r) return 0;
  if (b && b->level > 0) return 0;
  th = T->cls && T->fn && T->fn->thisd ? cs_rv (cs_ref (T->fn->thisd)) : 0;
  o = th;
  /* (M2 Q18: its class's, else its base's, and so on: the first class of the chain that has the name) */
  for (;;) {
    /* (Q13: a static member, also in a static method or a static member's value) */
    e = cx_static_named (r, n, 1);
    if (e) return e;
    /* (M2 Q21: through the base that has the name) */
    if (!th) { int bk = cx_name_k (r, n->text, n->len, n); if (bk < 0) return 0; r = r->bases[bk]; continue; }
    e = cx_method_ref (o, arrow, r, n);
    if (e) {
      x = e;
      while (x->k == E_MEM && x->nk && x->kid[0] != th) x = x->kid[0];
      x->bare = 1;
      return e;
    }
    np = 0;
    f = cs_find_field (r, n->text, n->len, path, &np);
    if (f) break;
    /* (M2 Q21: the base that has the name) */
    {
      int bk = cx_name_k (r, n->text, n->len, n);
      if (bk < 0) return 0;
      /* (M2 Q24: a field a using-declaration of r brings has its access, and the bases below r are as it is; else r's
         base must be one that may be used here) */
      if (!nohop && cx_using_of (r, n->text, n->len)) { cx_using_acc (r, cx_using_of (r, n->text, n->len), n); nohop = 1; }
      else if (!nohop) cx_hop_check (r, bk, 0, n->text, n->len, n);
      o = cx_base_subk (o, arrow, r, bk);
      arrow = 0;
      r = r->bases[bk];
    }
  }
  e = cs_member_of (o, arrow, n);
  x = e;
  while (x->k == E_MEM && x->nk && x->kid[0] != th) x = x->kid[0];
  x->bare = 1;
  return e;
}
/* C++'s references (Q4, 2026-12-06, the user's 1a/2b/3b): T & and T && are addresses underneath (TY_PTR, its ref
   1 or 2), written & reference and && moved in a type run; every use of one is written out, its dereference
   explicit (r / * pointer), and so is every binding (n / & address) */
static int cx_is_ref (struct cs_ty *t) { struct cs_ty *c = cs_canon (t); return c->k == TY_PTR && c->ref; }
/* C++ (M2 Q18): whether class d derives from class b (its base, or its base's, and so on; M2 Q21: through any of its
   bases) */
static int cx_derives (struct cs_rec *d, struct cs_rec *b)
{
  int k = 0;
  if (!d || !b || d == b) return 0;
  while (k < d->nbase) { if (d->bases[k] == b || cx_derives (d->bases[k], b)) return 1; k++; }
  return 0;
}
/* C++ (M2 Q21): how many of d's bases are b or derive from b (more than 1: b is an ambiguous base of d); the first's
   index in *k */
static int cx_base_to (struct cs_rec *d, struct cs_rec *b, int *k)
{
  int i = 0, n = 0;
  while (d && i < d->nbase) {
    struct cs_rec *x = d->bases[i];
    if (x == b || cx_derives (x, b)) { if (!n) *k = i; n += x == b ? 1 : cx_base_count (x, b); }
    i++;
  }
  /* (Q22, batch 3: a virtual base counted once) */
  if (n && d->nvb) n = cx_base_count (d, b);
  return n;
}
/* C++ (Q22, batch 3): 1 where d's subobject of class b is a virtual base or inside one */
static int cx_via_vbase (struct cs_rec *d, struct cs_rec *b)
{
  int i;
  for (i = 0; d && i < d->nvb; i++) if (d->vb[i] == b || cx_derives (d->vb[i], b)) return 1;
  return 0;
}
/* C++ (M2 Q21): the index of b among d's own bases, -1 where it is none of them */
static int cx_base_k_of (struct cs_rec *d, struct cs_rec *b)
{
  int k = 0;
  while (d && b && k < d->nbase) { if (d->bases[k] == b) return k; k++; }
  return -1;
}
/* C++ (M2 Q21): stops on a conversion of a d's object to its base b that it holds twice: 'A' is an ambiguous base of
   'D', as g++ says */
static void cx_ambiguous_base (struct cs_rec *d, struct cs_rec *b, struct node *where)
{
  struct cs_buf x;
  cs_b_init (&x);
  cs_b_byte (&x, '\'');
  if (b->tag) cs_b_bytes (&x, b->tag, b->tlen);
  cs_b_str (&x, "' is an ambiguous base of '");
  if (d->tag) cs_b_bytes (&x, d->tag, d->tlen);
  cs_b_byte (&x, '\'');
  cs_b_byte (&x, 0);
  cs_fail ((char *) x.p, where);
}
/* C++ (M2 Q21): how many subobjects of class b an object of class d holds (d itself not counted); Q22 (batch 3): a
   virtual base one, however many paths lead to it: the non-virtual ones of d, then of each of its virtual bases */
static int cx_nvcount (struct cs_rec *d, struct cs_rec *b)
{
  int i = 0, n = 0;
  while (d && i < d->nbase) { if (!d->bvirt[i]) n += d->bases[i] == b ? 1 : cx_nvcount (d->bases[i], b); i++; }
  return n;
}
static int cx_base_count (struct cs_rec *d, struct cs_rec *b)
{
  int i = 0, n;
  if (!d) return 0;
  n = cx_nvcount (d, b);
  while (i < d->nvb) { n += (d->vb[i] == b) + cx_nvcount (d->vb[i], b); i++; }
  return n;
}
/* the object a reference e (a value of the reference type) names: e / * pointer */
static struct cs_ex *cx_deref (struct cs_ex *e)
{
  struct cs_ty *c = cs_canon (e->t);
  struct cs_ex *x = cs_mk1 (E_UN, c->to, 1, e->lv ? cs_rv (e) : e);
  return cs_named (x, "*");
}
/* an arm of a ? : that is an object (its value taken by C's lvalue conversion only), or 0 */
static struct cs_ex *cx_object_of (struct cs_ex *x)
{
  if (x->k == E_ICE && x->op == CK_LVALUETORVALUE && x->nk && x->kid[0]->lv) return x->kid[0];
  return 0;
}
/* a reference of type rt bound to a (an object: its address; a value bound to a const T & or a T &&: the address
   of a temporary that holds it, C's compound literal (: / (cast / int) / 7) / & address, or the class value's
   (: / F / 3) / & address) (the master, 2026-12-08: no new meaning of & address) */
static struct cs_ex *cx_bind (struct cs_ty *rt, struct cs_ex *a, struct node *where)
{
  struct cs_ty *c = cs_canon (rt), *r = c->to, *at;
  struct cs_ex *x;
  int same;
  while (a->k == E_PAREN && a->nk) a = a->kid[0];
  at = cs_unqual (cs_canon (a->t));
  same = cs_same_ty (cs_unqual (cs_canon (r)), at);
  if (!a->lv && a->k == E_COND && !cs_is_rec (r)) {
    /* (C++'s ? : of two objects of one type is an object: bound as the ? : of the two bindings, i / ? / y / & address /
       : / x / & address, Q6's example) */
    struct cs_ex *oa = cx_object_of (a->kid[1]), *ob = cx_object_of (a->kid[2]);
    if (!oa || !ob || !cs_same_ty (oa->t, ob->t)) cs_fail ("not yet: a reference bound to a ? : of values (or of objects of two types)", where);
    x = cs_mk (E_COND, rt, 0);
    cs_add (x, a->kid[0]);
    cs_add (x, cx_bind (rt, oa, where));
    cs_add (x, cx_bind (rt, ob, where));
    return x;
  }
  /* (an object cast to its class's && binds as an object does: its address, Q8) */
  if (a->xv && same) { x = cs_mk1 (E_UN, rt, 0, a); return cs_named (x, "&"); }
  if (a->lv && c->ref == 2) cs_fail ("not yet: an rvalue reference bound to an object (std::move, question 11)", where);
  if (a->lv && cs_kind (a->t) == TY_FUNC) cs_fail ("not yet: a reference to a function", where);
  /* (M2 Q18: an object of a derived class bound to a reference of its base: its base subobject's address, written as the
     object's, q / & address: ttpc converts it) */
  if (!same && cs_is_rec (r) && (at->k == TY_STRUCT) && at->rec && cx_derives (at->rec, cs_canon (r)->rec)) {
    int ar = 0;
    if (!a->lv) cs_fail ("not yet: a reference of a base class bound to a value of a derived class", where);
    a = cx_up_to (a, &ar, at->rec, cs_canon (r)->rec);
    at = cs_unqual (cs_canon (a->t));
    same = 1;
  }
  if (a->lv && same && !(a->k == E_MEM && a->fd && a->fd->width >= 0)) {
    if ((cs_quals (a->t) & ~cs_quals (r)) & (Q_CONST | Q_VOLATILE)) cs_fail ("a reference that drops the object's const or volatile", where);
    x = cs_mk1 (E_UN, rt, 0, a);
    return cs_named (x, "&");
  }
  if (c->ref == 1 && !(cs_quals (r) & Q_CONST)) {
    if (a->lv) cs_fail ("not yet: a reference bound to an object of another type (a base class, question 16)", where);
    cs_fail ("a reference (not const) bound to a value", where);
  }
  if (cs_quals (r) & Q_VOLATILE) cs_fail ("not yet: a volatile reference bound to a value", where);
  if (cs_is_rec (r)) {
    if (!same) {
      /* (Q7: the temporary of a user-defined conversion to the class: its constructor's class value, (: / Num / 7) /
         & address, or a conversion operator's call) */
      struct cs_ex *u = cx_user_conv (cs_unqual (r), a, 0, where);
      if (!u) cs_fail ("a reference bound to a value of another type that no constructor or conversion operator converts", where);
      a = u;
    }
    if (a->k == E_CALL) {
      /* (a call of a function by its name: ttpc keeps its result in a temporary; a method's or a pointer's not yet) */
      struct cs_ex *f = a->kid[0];
      while ((f->k == E_ICE || f->k == E_PAREN) && f->nk) f = f->kid[0];
      if (f->k != E_REF || !f->d || f->d->k != DK_FUNC || f->d->cls) cs_fail ("not yet: a reference bound to the class result of a call that is no function's by its name", where);
    } else if (a->k != E_CONSTRUCT) cs_fail ("not yet: a reference bound to a class value that is no constructor's or call's", where);
    x = cs_mk1 (E_UN, rt, 0, a);
    return cs_named (x, "&");
  }
  if (!cs_is_scalar (r)) cs_fail ("not yet: a reference bound to a value of that type", where);
  {
    struct cs_ty *u = cs_unqual (r);
    struct cs_ex *il = cs_mk1 (E_INIT, u, 0, cs_assign_conv (u, a));
    x = cs_mk1 (E_UN, rt, 0, cs_mk1 (E_CLIT, u, 1, il));
    return cs_named (x, "&");
  }
}
/* how many temporaries of a class with a destructor e makes (a constructor's value, a call's class result) */
static long cx_ntemps (struct cs_ex *e)
{
  long n = 0, i = 0;
  if (!e) return 0;
  if ((e->k == E_CONSTRUCT || e->k == E_CALL) && cx_class_with (e->t, 3)) n = 1;
  while (i < e->nk) { n += cx_ntemps (e->kid[i]); i++; }
  return n;
}
/* a reference declared with its binding e (cx_bind's): its temporary, if it binds one, lives as long as the
   reference (Q3), so ttpc keeps a reference's declaration's temporaries to its block's end; C++ ends the others
   at the declaration's end, so a declaration that makes others stops here; a global or a static one binds none */
static void cx_ref_decl (struct cs_decl *d, struct cs_ex *e, int where, struct node *at)
{
  struct cs_ex *b = e->k == E_UN && e->nk ? e->kid[0] : 0;
  long bound = b && (b->k == E_CONSTRUCT || b->k == E_CALL) && cx_class_with (b->t, 3) ? 1 : 0;
  if (b && (b->k == E_CONSTRUCT || b->k == E_CALL) && cs_is_rec (b->t) && (where == 0 || d->sc == SC_STATIC))
    cs_fail ("not yet: a global or static reference bound to a class's temporary", at);
  if (cx_ntemps (e) != bound) cs_fail ("not yet: a reference declared with temporaries other than the one it binds", at);
}
/* C++'s locals of a class with a constructor or destructor (the user's choice, Q5's 1B, 2026-12-09): the declaration
   only reserves the local (t: / S); its constructor is a statement of its own after it, the method-call shape
   (t / S / 5, t / S / .), and its destructor is called at every exit of its block, newest first (t / ~S / .): its
   end, a return (after its value is taken), a break or continue out of it, a goto out of it */
struct cx_live { struct cs_decl *d; long blk; };
struct cx_lab { unsigned char *name; long nlen; long lk; long *blks; long nb; };
struct cx_lv {
  struct cx_live live[256]; long n;
  long brk, cont;               /* the height of live at the innermost loop or switch (break) and loop (continue); -1 none */
  long blks[64]; long nblk; long nextblk;
  struct cx_lab labs[256]; long nlabs;
  struct cs_decl *fn; long nret;
  struct cs_decl *nrv;           /* the named return value (cx_nrv) or 0 */
};
static struct cx_lv *CXL;
/* the call of the method d on the object o, the arguments a (na, converted already) */
static struct cs_ex *cx_call_ex (struct cs_ex *o, struct cs_decl *d, struct cs_ex **a, long na)
{
  struct cs_ex *m = cs_mk1 (E_MEM, d->t, 0, o), *e;
  struct cs_ty *ft = cs_canon (d->t);
  long i = 0;
  /* (Q15: a local's constructor or destructor csema writes, a conversion operator: its access) */
  cx_acc_fn (d, o ? o->src : 0);
  m->name = d->name;
  m->nlen = d->nlen;
  m->d = d;
  cx_auto_used (ft, 0);
  e = cs_mk (E_CALL, cs_unqual (ft->to), 0);
  cs_add (e, cs_rv (m));
  while (i < na) { cs_add (e, a[i]); i++; }
  return e;
}
/* a local that cx_locals takes: of a class with a constructor or destructor, not static, not extern */
static int cx_local_obj (struct cs_decl *d)
{
  return d->k == DK_VAR && d->local && d->sc != SC_STATIC && d->sc != SC_EXTERN && cx_class_with (d->t, 0);
}
/* the labels of a function and the blocks around each (a pre-pass, its blocks numbered as cx_lw numbers them) */
static void cx_labs (struct cs_st *s)
{
  long i = 0;
  if (!s) return;
  if (s->k == S_BLOCK) {
    if (CXL->nblk == 64) cs_fail ("not yet: blocks nested more than 64 deep with a class's locals", s->src);
    CXL->blks[CXL->nblk++] = CXL->nextblk++;
    while (i < s->nk) { cx_labs (s->kid[i]); i++; }
    CXL->nblk--;
    return;
  }
  if (s->k == S_LABEL) {
    struct cx_lab *l;
    long j = 0;
    if (CXL->nlabs == 256) cs_fail ("not yet: more than 256 labels in a function with a class's locals", s->src);
    l = &CXL->labs[CXL->nlabs++];
    l->name = s->name; l->nlen = s->nlen; l->lk = s->lk; l->nb = CXL->nblk;
    l->blks = alloc ((CXL->nblk + 1) * sizeof (long));
    while (j < CXL->nblk) { l->blks[j] = CXL->blks[j]; j++; }
  }
  cx_labs (s->a);
  cx_labs (s->b);
}
/* the destructor calls of live[from..] into out, newest first */
static void cx_dtors_but (long from, struct cs_st *out, struct cs_st *at, struct cs_decl *but)
{
  long i = CXL->n;
  while (i > from) {
    struct cs_decl *d = CXL->live[i - 1].d, *x = cx_structor_of (cs_canon (d->t)->rec, 3);
    if (d != but) cs_st_add (out, cx_st_of (cx_call_ex (cs_ref (d), x, 0, 0), at->src, at->off));
    i--;
  }
}
static void cx_dtors (long from, struct cs_st *out, struct cs_st *at) { cx_dtors_but (from, out, at, 0); }
/* ---- C++ (Q8's 4a, the user's "like g++"): the named return value, the local a function's returns build in the
   result's place, as g++ 16 picks it (the same at -O0 and -O2): the function's first return in its order returns a
   local of its result's class by name (return t; or return (t);, not a parameter, not a reference, not (B &&) t), and
   no later return inside that local's scope returns another value; else none. A return of it is no copy and destroys
   it not; every other return of a local or a parameter moves it, of another object copies it ---- */
/* the local a return (objret) returns by its name, or 0 */
static struct cs_decl *cx_ret_local (struct cs_st *s)
{
  struct cs_ex *x = s->e;
  if (!s->objret || !x) return 0;
  while (x->k == E_PAREN && x->nk) x = x->kid[0];
  if (x->k != E_REF || x->xv || !x->d || x->d->k != DK_VAR || !x->d->local || x->d->sc == SC_STATIC || x->d->sc == SC_EXTERN) return 0;
  return x->d;
}
struct cx_nrvw { int first, drop; struct cs_decl *v; struct cs_decl *scope[1024]; long n; };
static void cx_nrv_walk (struct cs_st *s, struct cx_nrvw *w)
{
  long i = 0, h;
  if (!s) return;
  if (s->k == S_BLOCK) {
    h = w->n;
    while (i < s->nk) { cx_nrv_walk (s->kid[i], w); i++; }
    w->n = h;
    return;
  }
  if (s->k == S_DECL) {
    struct cs_dl *l = s->dl;
    while (l) {
      if (l->kind == 0 && l->d) {
        if (w->n == 1024) cs_fail ("not yet: more than 1024 locals in scope in a function that returns a class's object", s->src);
        w->scope[w->n++] = l->d;
      }
      l = l->nxt;
    }
    return;
  }
  if (s->k == S_RETURN) {
    struct cs_decl *d = cx_ret_local (s);
    if (!w->first) { w->first = 1; w->v = d; return; }
    while (w->v && d != w->v && i < w->n) { if (w->scope[i] == w->v) w->drop = 1; i++; }
    return;
  }
  cx_nrv_walk (s->a, w);
  cx_nrv_walk (s->b, w);
}
static struct cs_decl *cx_nrv (struct cs_st *body)
{
  struct cx_nrvw *w = alloc (sizeof (struct cx_nrvw));
  cx_nrv_walk (body, w);
  return w->drop ? 0 : w->v;
}
/* a return's (objret) value that is no named return value: a local's or a parameter's move, another object's copy (a
   class of copy members), or the object itself, copied as C copies (a class with only a destructor) */
static struct cs_ex *cx_ret_value (struct cs_st *s)
{
  struct cs_ty *rt = cs_canon (CXL->fn->t)->to;
  struct cs_ex *x = s->e, *y;
  while (x->k == E_PAREN && x->nk) x = x->kid[0];
  if (x->k == E_REF && !x->xv && x->d && (x->d->k == DK_PARAM || (x->d->k == DK_VAR && x->d->local && x->d->sc != SC_STATIC && x->d->sc != SC_EXTERN))) {
    y = alloc (sizeof (struct cs_ex));
    *y = *x;
    y->lv = 0;
    y->xv = 1;
    x = y;
  }
  if (cx_plain_copy (cs_canon (rt)->rec)) return cs_assign_conv (rt, x);
  return cx_copy_value (rt, x, s->src);
}
static int cx_jumps (struct cs_st *s) { return s && (s->k == S_RETURN || s->k == S_BREAK || s->k == S_CONTINUE || s->k == S_GOTO); }
static void cx_lw (struct cs_st *s, struct cs_st *out);
/* s, a statement under another (an if's, a loop's, a label's): one statement, or a block of what cx_lw made */
static struct cs_st *cx_lw1 (struct cs_st *s)
{
  struct cs_st *b;
  if (!s) return 0;
  if (s->k == S_DECL && s->dl && s->dl->kind == 0 && cx_local_obj (s->dl->d)) cs_fail ("not yet: a class's local declared as a label's, a case's or a loop's statement", s->src);
  b = cs_st_new (S_BLOCK, s->src);
  b->off = s->off;
  cx_lw (s, b);
  if (b->nk == 1) return b->kid[0];
  return b;
}
static void cx_lw (struct cs_st *s, struct cs_st *out)
{
  long i = 0, h = CXL->n, oldb, oldc;
  if (s->k == S_BLOCK) {
    struct cs_st *b = cs_st_new (S_BLOCK, s->src);
    long id = CXL->nextblk++;
    b->off = s->off;
    while (i < s->nk) {
      struct cs_st *k = s->kid[i];
      if (k->k == S_DECL) {
        struct cs_dl *l = k->dl, *q = l;
        int split = 0;
        /* (a declaration of more than one, a class's local among them: one declaration each, in their order, its
           constructor's call right after it, so that Num x (7), y = x; builds x before y copies it) */
        while (l && l->nxt && q) { if (q->kind == 0 && q->d && cx_local_obj (q->d)) split = 1; q = q->nxt; }
        if (!split) cs_st_add (b, k);
        while (l) {
          struct cs_decl *d = l->d;
          if (split) {
            struct cs_st *ds = cs_st_new (S_DECL, k->src);
            struct cs_dl *one = alloc (sizeof (struct cs_dl));
            *one = *l;
            one->nxt = 0;
            ds->dl = one;
            ds->dlast = one;
            ds->off = k->off;
            cs_st_add (b, ds);
          }
          if (l->kind == 0 && d && cx_local_obj (d)) {
            if (cs_canon (d->t)->k != TY_STRUCT && cs_canon (d->t)->k != TY_UNION) cs_fail ("not yet: a class's local of that type", k->src);
            if (d->ctor) cs_st_add (b, cx_st_of (cx_call_ex (cs_ref (d), d->ctor, d->cargs, d->ncargs), k->src, k->off));
            d->ctor = 0;
            d->ncargs = 0;
            d->cxdone = 1;
            if (cx_structor_of (cs_canon (d->t)->rec, 3)) {
              if (CXL->n == 256) cs_fail ("not yet: more than 256 live locals of classes with destructors", k->src);
              CXL->live[CXL->n].d = d;
              CXL->live[CXL->n].blk = id;
              CXL->n++;
            }
          }
          l = l->nxt;
        }
      } else cx_lw (k, b);
      i++;
    }
    if (CXL->n > h && !(b->nk && cx_jumps (b->kid[b->nk - 1]))) cx_dtors (h, b, s);
    CXL->n = h;
    cs_st_add (out, b);
    return;
  }
  switch (s->k) {
  case S_RETURN: {
    struct cs_decl *nv = 0;
    if (s->objret) {
      if (CXL->nrv && cx_ret_local (s) == CXL->nrv) nv = CXL->nrv;
      else s->e = cx_ret_value (s);
    }
    if (CXL->n) {
      /* (a return's value first, in csema's local returned of the function's result type: a class's value is that
         local itself, never destroyed, the caller's; then the destructors) */
      if (s->e && !cs_is_void (s->e->t) && !nv) {
        long long v;
        if (!cs_eval (s->e, &v)) {
          /* (its value first, in a local of the function's result type, then the destructors) */
          struct cs_decl *r = alloc (sizeof (struct cs_decl));
          struct cs_st *ds = cs_st_new (S_DECL, s->src);
          struct cs_dl *l = alloc (sizeof (struct cs_dl));
          struct cs_buf nb;
          cs_b_init (&nb);
          cs_b_str (&nb, "returned");
          CXL->nret++;
          if (CXL->nret > 1) { cs_b_byte (&nb, ' '); cs_b_ll (&nb, CXL->nret); }
          r->k = DK_VAR;
          r->name = nb.p;
          r->nlen = nb.n;
          r->t = T->fnret;
          r->local = 1;
          r->cxdone = 2;
          r->init = s->e;
          r->hasinit = 1;
          r->off = s->off;
          cs_fn_local (r);
          l->d = r;
          ds->dl = l;
          ds->off = s->off;
          cs_st_add (out, ds);
          s->e = cs_rv (cs_ref (r));
        }
      }
      cx_dtors_but (0, out, s, nv);
    }
    cs_st_add (out, s);
    return; }
  case S_BREAK:
    if (CXL->brk >= 0) cx_dtors (CXL->brk, out, s);
    cs_st_add (out, s);
    return;
  case S_CONTINUE:
    if (CXL->cont >= 0) cx_dtors (CXL->cont, out, s);
    cs_st_add (out, s);
    return;
  case S_GOTO: {
    long j = 0, from = CXL->n;
    struct cx_lab *l = 0;
    while (j < CXL->nlabs) { if (cs_eqb (CXL->labs[j].name, CXL->labs[j].nlen, s->name, s->nlen) && CXL->labs[j].lk == s->lk) l = &CXL->labs[j]; j++; }
    if (!l && CXL->n) cs_fail ("not yet: a goto to a label csema does not find, past a class's locals", s->src);
    while (l && from > 0) {
      long q = 0, in = 0;
      while (q < l->nb) { if (l->blks[q] == CXL->live[from - 1].blk) in = 1; q++; }
      if (in) break;
      from--;
    }
    if (l) cx_dtors (from, out, s);
    cs_st_add (out, s);
    return;
  }
  case S_IGOTO:
    if (CXL->n) cs_fail ("not yet: a computed goto past a class's locals", s->src);
    cs_st_add (out, s);
    return;
  case S_IF:
    s->a = cx_lw1 (s->a);
    s->b = cx_lw1 (s->b);
    cs_st_add (out, s);
    return;
  case S_WHILE: case S_DO: case S_FOR:
    if (s->k == S_FOR && s->a && s->a->k == S_DECL && s->a->dl && s->a->dl->kind == 0 && cx_local_obj (s->a->dl->d)) cs_fail ("not yet: a class's local declared in a for", s->src);
    oldb = CXL->brk; oldc = CXL->cont;
    CXL->brk = CXL->n; CXL->cont = CXL->n;
    if (s->k == S_FOR) s->b = cx_lw1 (s->b); else s->a = cx_lw1 (s->a);
    CXL->brk = oldb; CXL->cont = oldc;
    cs_st_add (out, s);
    return;
  case S_SWITCH:
    oldb = CXL->brk;
    CXL->brk = CXL->n;
    s->a = cx_lw1 (s->a);
    CXL->brk = oldb;
    cs_st_add (out, s);
    return;
  case S_CASE: case S_DEFAULT: case S_LABEL:
    s->a = cx_lw1 (s->a);
    cs_st_add (out, s);
    return;
  }
  cs_st_add (out, s);
}
/* a function's or method's body, after it is read: its class locals' calls written (cx_lw) */
static struct cs_st *cx_locals (struct cs_decl *fn, struct cs_st *body)
{
  struct cx_lv *saved = CXL;
  struct cs_st *out;
  if (!T->cxx || !body) return body;
  CXL = alloc (sizeof (struct cx_lv));
  CXL->brk = -1;
  CXL->cont = -1;
  CXL->fn = fn;
  CXL->nrv = cx_nrv (body);
  cx_labs (body);
  CXL->nextblk = 0;
  out = cs_st_new (S_BLOCK, body->src);
  cx_lw (body, out);
  CXL = saved;
  return out->kid[0];
}
/* ---- operators (Q6, the user's 1a and 2a of 2026-12-12): an operator on a class operand is a call of its operator
   function, named as C++ names it (operator+, operator[], operator(), operator++): a method in the path shape
   (a / operator+ / b), a free function as a call (operator* / 2 / c); postfix ++ and -- pass 0; C's own operators on
   ints, doubles and pointers stay infix ---- */
/* 2 for an operand of a class, 1 of an enum, else 0 */
static int cx_op_kind (struct cs_ex *x)
{
  struct cs_ty *c;
  if (!x || !x->t) return 0;
  c = cs_canon (x->t);
  if (c->k == TY_STRUCT || c->k == TY_UNION) return 2;
  if (c->k == TY_ENUM) return 1;
  return 0;
}
/* whether a class's = of its own class is C's copy (no field of a class whose = is a method of its own) */
static int cx_plain_assign (struct cs_rec *r)
{
  struct cs_field *f = r->first;
  /* (M2 Q19: a dynamic class's assignment keeps the vptr: its fields one by one) */
  if (r->dyn) return 0;
  while (f) {
    struct cs_ty *c = cs_canon (f->t);
    while (c->k == TY_ARRAY) c = cs_canon (c->to);
    if ((c->k == TY_STRUCT || c->k == TY_UNION) && c->rec) {
      if (cx_find_meth (c->rec, (unsigned char *) "operator=", 9, 1) || !cx_plain_assign (c->rec)) return 0;
    }
    f = f->nxt;
  }
  return 1;
}
/* 1 if the constructor d of r is a copy or move constructor (its first parameter a reference to r, Q8) */
static int cx_is_copy_ctor (struct cs_decl *d, struct cs_rec *r)
{
  struct cs_ty *ft = cs_canon (d->t), *p;
  if (d->mkind != 2 || ft->np < 1) return 0;
  p = cs_canon (ft->ps[0]);
  if (p->k != TY_PTR || !p->ref) return 0;
  p = cs_canon (cs_unqual (p->to));
  return (p->k == TY_STRUCT || p->k == TY_UNION) && p->rec == r;
}
/* 1 if r has a copy or move constructor of its own */
static int cx_own_copy (struct cs_rec *r)
{
  long i = 0;
  while (i < r->nmeth) { if (cx_is_copy_ctor (r->meth[i], r)) return 1; i++; }
  return 0;
}
/* 1 if r (nor a field's class, nor theirs) has no copy or move constructor of its own: its copy is C's copy of its bytes
   (the user, Q8: a class with no copy members of its own, nor in its fields, keeps C's) */
static int cx_plain_copy (struct cs_rec *r)
{
  struct cs_field *f = r->first;
  long i = 0;
  /* (M2 Q19: a dynamic class's copy stores its own vptr: a constructor) */
  if (r->dyn) return 0;
  while (i < r->nmeth) { if (cx_is_copy_ctor (r->meth[i], r)) return 0; i++; }
  while (f) {
    struct cs_ty *c = cs_canon (f->t);
    while (c->k == TY_ARRAY) c = cs_canon (c->to);
    if ((c->k == TY_STRUCT || c->k == TY_UNION) && c->rec && !cx_plain_copy (c->rec)) return 0;
    f = f->nxt;
  }
  return 1;
}
/* 1 if a copy (what 1: construction, 2: assignment) of an object of r is deleted: r declares a move member and not
   that copy member (delcopy), or r has no such member and a field's class's is deleted, as C++ deletes it */
static int cx_copy_deleted (struct cs_rec *r, int what)
{
  struct cs_field *f = r->first;
  long i = 0;
  if (r->delcopy & what) return 1;
  while (i < r->nmeth) { if (what == 1 ? cx_is_copy_ctor (r->meth[i], r) : cx_is_copy_assign (r->meth[i], r)) return 0; i++; }
  while (f) {
    struct cs_ty *c = cs_canon (f->t);
    while (c->k == TY_ARRAY) c = cs_canon (c->to);
    if ((c->k == TY_STRUCT || c->k == TY_UNION) && c->rec && cx_copy_deleted (c->rec, what)) return 1;
    f = f->nxt;
  }
  return 0;
}
/* x copied into an object of type t as C copies (what as cx_copy_deleted): stops where C++ deletes that copy */
static void cx_copy_check (struct cs_ty *t, struct cs_ex *x, int what, struct node *where)
{
  struct cs_ty *c = cs_canon (t);
  if (!T->cxx || !x->lv || x->xv || !(c->k == TY_STRUCT || c->k == TY_UNION) || !c->rec || !cs_is_rec (x->t) || cs_canon (x->t)->rec != c->rec) return;
  if (cx_copy_deleted (c->rec, what))
    cs_fail (what == 1 ? "a copy of an object whose class declares a move constructor or move assignment and no copy constructor (deleted, as g++ has it)"
             : "an assignment of an object whose class declares a move constructor or move assignment and no copy assignment (deleted, as g++ has it)", where);
}
/* the operator sign (slen bytes) on the operands a (na: one for a unary operator, two for a binary one, the object and
   its arguments for [] and ()); post: a postfix ++ or --, which passes an int 0 too: the call of the operator function
   it means, or 0 where it is C's own operator. The candidates: the left operand's class's methods of that name, and
   but for =, [] and () the functions of that name in scope; the best by Q5's ranking, the method's object as its first */
static struct cs_decl *cx_builtin_conv (struct cs_ex *x, struct node *where);
static struct cs_ex *cx_operator (unsigned char *sign, long slen, struct cs_ex **a, long na, int post, struct node *where)
{
  struct cs_decl *c[256], *d;
  int isobj[256], kind = 0, mem, *ok;
  long n = 0, i = 0, nops = na + (post ? 1 : 0), nok = 0, nl = 8 + slen;
  struct cs_ex **ops, *e;
  struct cx_ics *s;
  struct cs_ty *ft;
  unsigned char *name;
  char *op = "operator";
  if (!T->cxx) return 0;
  mem = same (sign, slen, "=") || same (sign, slen, "[]") || same (sign, slen, "()");
  if (mem) kind = cx_op_kind (a[0]) == 2 ? 2 : 0;
  else while (i < na) { int k = cx_op_kind (a[i]); if (k > kind) kind = k; i++; }
  if (!kind) return 0;
  name = alloc (nl + 1);
  i = 0;
  while (i < 8) { name[i] = op[i]; i++; }
  while (i < nl) { name[i] = sign[i - 8]; i++; }
  ops = alloc ((nops + 1) * sizeof (struct cs_ex *));
  i = 0;
  while (i < na) { ops[i] = a[i]; i++; }
  if (post) ops[na] = cs_ex_of (nd_text ((unsigned char *) "0", 1));
  if (cx_op_kind (a[0]) == 2) {
    struct cs_rec *r = cs_canon (a[0]->t)->rec;
    /* (an assignment of an object of r: the copy and move assignments C++ makes, where it makes them, Q8's 2a) */
    if (same (sign, slen, "=") && na == 2 && r && cs_is_rec (a[1]->t) && cs_canon (a[1]->t)->rec == r) cx_impl_assigns (r, where);
    /* (batch 3: where r declares none, the operator functions of the base that does, as a member's name is found,
       ostringstream's << ostream's; not =, which r's own implicit one hides) */
    if (r && !same (sign, slen, "=") && !cx_find_meth (r, name, nl, 1)) { struct cs_rec *d = cx_decl_cls (r, name, nl); if (d) r = d; }
    i = 0;
    while (r && i < r->nmeth) {
      struct cs_decl *m = r->meth[i];
      if (m->mkind == 1 && cs_eqb (m->name, m->nlen, name, nl)) { if (n == 256) cs_fail ("not yet: more than 256 operator functions of one operator", where); isobj[n] = 1; c[n++] = m; }
      i++;
    }
  }
  if (!mem) {
    struct cs_decl *f = cs_nlook (name, nl, 0), *fns[256];
    long nf = 0, j = 0;
    if (f && f->k == DK_FUNC) nf = cx_overloads (f, fns, where);
    /* (Q9: and the operator functions of its operands' classes' namespaces, argument-dependent lookup) */
    cx_adl (name, nl, a, na, where);
    while (j < cx_adl_n) { nf = cx_add_fn (fns, nf, cx_adl_c[j], where); j++; }
    cx_adl_n = 0;
    j = 0;
    while (j < nf) { if (n == 256) cs_fail ("not yet: more than 256 operator functions of one operator", where); isobj[n] = 0; c[n++] = fns[j]; j++; }
  }
  s = alloc ((n + 1) * (nops + 1) * sizeof (struct cx_ics));
  ok = alloc ((n + 1) * sizeof (int));
  i = 0;
  while (i < n) {
    struct cx_ics *ics = &s[i * (nops + 1)];
    if (isobj[i]) {
      cx_ics_none (&ics[0]);
      ics[0].ok = 1;
      ok[i] = cx_viable (c[i], 1, cs_quals (ops[0]->t), ops + 1, nops - 1, ics + 1);
    } else ok[i] = cx_viable (c[i], 0, 0, ops, nops, ics);
    nok += ok[i];
    i++;
  }
  if (!nok) {
    /* (C's own: an enum's, a class's , and unary &, and a class's = where it is C's copy) */
    if (kind == 1) { cx_scoped_op (sign, slen, a, na, where); return 0; }
    if (same (sign, slen, ",") || (na == 1 && same (sign, slen, "&"))) return 0;
    if (same (sign, slen, "=")) {
      if (!cx_plain_assign (cs_canon (a[0]->t)->rec)) cs_fail ("not yet: an implicit operator= that calls a field's (question 8)", where);
      return 0;
    }
    /* (Q7: !, && and || test a class operand by its conversion to bool; C's other operators take a class operand by its
       conversion operator) */
    i = 0;
    if (same (sign, slen, "!") || same (sign, slen, "&&") || same (sign, slen, "||")) {
      while (i < na) { a[i] = cx_truth (a[i], where); i++; }
      return 0;
    }
    while (i < na) {
      if (cx_op_kind (a[i]) == 2) {
        struct cs_decl *f = cx_builtin_conv (a[i], where);
        struct cs_ex *x = a[i];
        if (!f) cs_fail ("an operator on a class operand that no operator function and no conversion operator takes", where);
        while (x->k == E_PAREN && x->nk) x = x->kid[0];
        x = cx_call_ex (x, f, 0, 0);
        x->src = where;
        if (cx_is_ref (x->t)) x = cx_deref (x);
        a[i] = x;
      }
      i++;
    }
    return 0;
  }
  if (same (sign, slen, ",") || same (sign, slen, "&&") || same (sign, slen, "||")) cs_fail ("not yet: an overloaded , && or || (its operands lose C's order)", where);
  if (na == 1 && same (sign, slen, "&")) cs_fail ("not yet: an overloaded unary &", where);
  d = cx_usable (cx_rank (c, n, nops, s, ok, where), where);
  i = 0;
  while (c[i] != d) i++;
  {
    /* (C's own operator through a class operand's conversion operator competes where the operator function takes an
       operand by a user-defined conversion: not yet) */
    long k = 0, user = 0, conv = 0;
    while (k <= nops) { if (s[i * (nops + 1) + k].rank == 3) user = 1; k++; }
    k = 0;
    while (user && !mem && k < na) { if (cx_op_kind (a[k]) == 2 && cx_builtin_conv (a[k], where)) conv = 1; k++; }
    if (conv) cs_fail ("not yet: an operator function that takes an operand by a conversion, beside C's own operator through a conversion operator", where);
  }
  if (kind == 1) {
    /* (an enum's operand: C's own operator competes, by a promotion; an operator function of exact matches wins) */
    long k = 1;
    while (k <= nops) { if (s[i * (nops + 1) + k].rank) cs_fail ("not yet: an operator function on an enum operand that C's own operator competes with", where); k++; }
  }
  if (same (sign, slen, "=") && cs_same_ty (cs_unqual (cs_canon (ops[1]->t)), cs_unqual (cs_canon (ops[0]->t)))) {
    /* (an operator= of the class's own type beside one C++ makes itself: question 8's) */
    struct cs_ty *pt0 = cs_canon (cs_canon (d->t)->ps[0]);
    if (pt0->k == TY_PTR) pt0 = cs_canon (pt0->to);
    if (!cs_same_ty (cs_unqual (pt0), cs_unqual (cs_canon (ops[0]->t)))) cs_fail ("not yet: an implicit operator= beside the class's own (question 8)", where);
  }
  ft = cs_canon (d->t);
  cx_auto_used (ft, where);
  e = cs_mk (E_CALL, cs_unqual (ft->to), 0);
  if (isobj[i]) {
    struct cs_ex *m = cs_mk1 (E_MEM, d->t, 0, ops[0]);
    m->name = d->name;
    m->nlen = d->nlen;
    m->d = d;
    cs_add (e, cs_rv (m));
    {
      /* (operator () of defaults: the left-out arguments written, Q12) */
      struct cs_ex **xa = ops + 1;
      long nx = cx_dflt_fill (d, &xa, nops - 1, where);
      i = 0;
      while (i < nx) { cs_add (e, cs_param_conv (ft->ps[i], xa[i])); i++; }
    }
  } else {
    struct cs_ex *f = cs_ref (d->ualias ? d->ualias : d);
    f->ovl = 0;
    cs_add (e, cs_rv (f));
    i = 0;
    while (i < nops) { cs_add (e, cs_param_conv (ft->ps[i], ops[i])); i++; }
  }
  e->src = where;
  if (cx_is_ref (e->t)) return cx_deref (e);
  cx_acc_dtor (e->t, where);
  return e;
}
/* ---- conversions (Q7, the user's 1a, 2a and 3a of 2026-12-13): csema writes each implicit one out: a converting
   constructor as its call (a local's: t / Fd int / 5) or as a class value, a conversion operator as a method call
   (a / operator bool / .), in conditions and as the operand of !, && and || and ?: too; at most one a value, C's own
   conversions before and after it; one ranks below C's own in overloading (Q5's), two that tie stop. A conversion
   operator is named operator and its type's words (operator bool, operator const char * pointer: cl_vmeth); explicit
   is a mark in the tree, first under the name, before const ---- */
static int cx_newdel_name (unsigned char *p, long n);
/* 1 if d is a global operator new or new[] of one parameter (its size) or operator delete or delete[] of one (the
   address): the ones a new or delete calls, which keep their plain names beside their overloads (placement's), as ttpc
   calls them (Q10) */
static int cx_usual_op (struct cs_decl *d)
{
  struct cs_ty *c = cs_canon (d->t);
  long b = d->nlen;
  int k;
  /* (a class's own: S::operator new, the user's (a) of 2026-12-16) */
  while (b > 1 && !(d->name[b - 1] == ':' && d->name[b - 2] == ':')) b--;
  if (b <= 1) b = 0;
  k = cx_newdel_name (d->name + b, d->nlen - b);
  if (!k || d->cls || c->k != TY_FUNC || c->np != 1 || c->var) return 0;
  if (k == 1 || k == 3) return cs_canon (c->ps[0])->k == cs_canon (T->sizet)->k;
  return cs_is_ptr (c->ps[0]) && cs_is_void (cs_canon (c->ps[0])->to);
}
/* 1 if p (n bytes) is operator new (1), operator delete (2), operator new[] (3) or operator delete[] (4) */
static int cx_newdel_name (unsigned char *p, long n)
{
  if (n == 12 && cs_eqb (p, 12, (unsigned char *) "operator new", 12)) return 1;
  if (n == 15 && cs_eqb (p, 15, (unsigned char *) "operator delete", 15)) return 2;
  if (n == 14 && cs_eqb (p, 14, (unsigned char *) "operator new[]", 14)) return 3;
  if (n == 17 && cs_eqb (p, 17, (unsigned char *) "operator delete[]", 17)) return 4;
  return 0;
}
/* 1 if p (n bytes) is a conversion operator's name as cparse spells it: operator, a space, its type */
static int cx_conv_name (unsigned char *p, long n)
{
  /* (not operator new, operator delete and their [] ones: Q10's) */
  if (cx_newdel_name (p, n)) return 0;
  return n > 9 && p[0] == 'o' && p[8] == ' ' && cs_eqb (p, 8, (unsigned char *) "operator", 8);
}
/* a conversion operator's name in csema (dinf's, of its function type t): operator, byte 3, its result's signature, one
   name however the source spells the type; 1 if dinf names one */
static int cx_conv_canon (struct cs_dinfo *dinf, struct cs_ty *t, struct node *where)
{
  struct cs_ty *ft = cs_canon (t);
  struct cs_buf b;
  if (!T->cxx || !dinf->name) return 0;
  if (dinf->nlen > 9 && dinf->name[8] == 3 && cs_eqb (dinf->name, 8, (unsigned char *) "operator", 8)) return 1;
  if (!cx_conv_name (dinf->name, dinf->nlen)) return 0;
  if (ft->k != TY_FUNC || ft->np || ft->var) cs_fail ("a conversion operator with parameters", where);
  cs_b_init (&b);
  cs_b_str (&b, "operator");
  cs_b_byte (&b, 3);
  cx_sig (&b, ft->to);
  dinf->name = b.p;
  dinf->nlen = b.n;
  return 1;
}
/* a conversion operator's result as an object or value: what a reference result names */
static struct cs_ty *cx_conv_result (struct cs_decl *m)
{
  struct cs_ty *rt = cs_canon (m->t)->to;
  if (cx_is_ref (rt)) rt = cs_canon (rt)->to;
  return rt;
}
/* the user-defined conversion of x (of the type at) to the type pt into u: pt's class's constructors of one parameter
   that C's conversions reach from x, x's class's conversion operators whose result C's conversions take to pt; ctx 0 an
   implicit one (no explicit), 1 written (a cast, T (x): an explicit one too, a conversion operator's of pt exactly), 2 a
   condition's (pt bool: an explicit operator bool too). The best of each kind; one of each, or two of a kind that tie,
   is ambiguous */
static void cx_user_find (struct cs_ex *x, struct cs_ty *at, struct cs_ty *pt, int ctx, struct cx_uconv *u)
{
  struct cs_ty *ac = cs_canon (cs_unqual (at)), *pc = cs_canon (cs_unqual (pt));
  struct cs_decl *bc = 0, *bf = 0;
  struct cx_ics s, sb0;
  int saved = cx_nouser, tiec = 0, tief = 0, bfr = 0, oconst;
  long i;
  u->f = 0; u->byctor = 0; u->r2 = 0; u->amb = 0;
  if (cs_same_ty (ac, pc)) return;
  cx_nouser = 1;
  if ((pc->k == TY_STRUCT || pc->k == TY_UNION) && pc->rec) {
    struct cs_rec *r = pc->rec;
    i = 0;
    while (i < r->nmeth) {
      struct cs_decl *m = r->meth[i];
      struct cs_ty *ft = cs_canon (m->t);
      i++;
      /* (a converting constructor: one argument, its other parameters' defaults written at its call, Q12) */
      if (m->mkind != 2 || ft->np < 1 || cx_nreq (m) > 1 || ft->var || (m->mexpl && ctx != 1)) continue;
      cx_ics (x, ft->ps[0], &s);
      if (!s.ok) continue;
      if (!bc) { bc = m; sb0 = s; tiec = 0; continue; }
      {
        int c = cx_ics_cmp (&s, &sb0);
        if (c > 0) { bc = m; sb0 = s; tiec = 0; }
        else if (c == 0) tiec = 1;
      }
    }
  }
  oconst = (cs_quals (at) & Q_CONST) != 0;
  if ((ac->k == TY_STRUCT || ac->k == TY_UNION) && ac->rec) {
    struct cs_rec *r = ac->rec;
    i = 0;
    while (i < r->nmeth) {
      struct cs_decl *m = r->meth[i];
      struct cs_ty *rt = cx_conv_result (m);
      struct cs_ex *v;
      i++;
      if (m->mkind != 1 || !m->conv || (oconst && !m->mconst)) continue;
      if (m->mexpl && !((ctx == 1 || ctx == 2) && cs_same_ty (cs_unqual (cs_canon (rt)), pc))) continue;
      /* (its result, an opaque value: never a null pointer constant) */
      v = cs_mk (E_OVE, cs_unqual (rt), 0);
      cx_value_ics (v, v->t, pc, &s);
      if (!s.ok) continue;
      if (!bf) { bf = m; bfr = s.rank; tief = 0; continue; }
      /* (the better conversion after it; then, on an object not const, the method not const) */
      if (s.rank < bfr || (s.rank == bfr && !oconst && bf->mconst && !m->mconst)) { bf = m; bfr = s.rank; tief = 0; }
      else if (s.rank == bfr && !(!oconst && m->mconst && !bf->mconst)) tief = 1;
    }
  }
  cx_nouser = saved;
  if ((bc && bf) || (bc && tiec) || (!bc && bf && tief)) { u->amb = 1; return; }
  if (bc) { u->f = bc; u->byctor = 1; u->r2 = 0; return; }
  if (bf) { u->f = bf; u->r2 = bfr; }
}
/* x converted to pt by its user-defined conversion (ctx as cx_user_find's): a class value its constructor builds (Fd / 5),
   or the conversion operator's call on x (a / operator bool / .) and C's conversion after it (none in a condition); 0
   where none converts it */
static struct cs_ex *cx_user_conv (struct cs_ty *pt, struct cs_ex *x, int ctx, struct node *where)
{
  struct cx_uconv u;
  struct cs_ex *e;
  while (x->k == E_PAREN && x->nk) x = x->kid[0];
  cx_user_find (x, cx_arg_type (x), pt, ctx, &u);
  if (u.amb) cs_fail ("a conversion that is ambiguous (two constructors or conversion operators take the value equally well)", where);
  if (!u.f) return 0;
  if (u.byctor) {
    /* (a class value names its constructor: of overloaded ones the variant, Fd int / 5, the user's choice of 2026-12-13) */
    e = cs_mk (E_CONSTRUCT, cs_unqual (pt), 0);
    long n1 = 1;
    /* (Q15: the constructor's access, the temporary's destructor's) */
    cx_acc_fn (u.f, where);
    cx_acc_dtor (pt, where);
    e->d = u.f;
    e->kid = cx_ctor_args (u.f, &x, &n1, where);
    e->nk = n1;
    e->room = n1 + 1;
    e->src = where;
    return e;
  }
  e = cx_call_ex (x, u.f, 0, 0);
  e->src = where;
  if (cx_is_ref (e->t)) e = cx_deref (e);
  if (ctx != 0 || cs_is_rec (pt)) return e;
  return cs_assign_conv (cs_unqual (pt), e);
}
/* (cs_assign_conv's, C++: a value of a class from another type or to another type, as an implicit conversion) */
static struct cs_ex *cx_conv_to (struct cs_ty *lt, struct cs_ex *r)
{
  struct cs_ty *lc, *rc;
  if (!T->cxx || cx_nouser || !r->t) return 0;
  lc = cs_canon (cs_unqual (lt));
  rc = cs_canon (cs_unqual (r->t));
  if (!(lc->k == TY_STRUCT || lc->k == TY_UNION || rc->k == TY_STRUCT || rc->k == TY_UNION)) return 0;
  if (cs_same_ty (lc, rc)) return 0;
  return cx_user_conv (lt, r, 0, r->src);
}
/* a condition's value (if, while, for, do, ?:, !, && and ||): of a class, its conversion to bool (contextual: an explicit
   operator bool too) */
static struct cs_ex *cx_truth (struct cs_ex *x, struct node *where)
{
  struct cs_ex *u;
  /* (a scoped enum's value is no condition, Q14) */
  if (T->cxx && x->t && cx_scoped (x->t)) cx_scoped_fail (where);
  if (!T->cxx || !x->t || !cs_is_rec (x->t)) return x;
  u = cx_user_conv (cs_basic (TY_BOOL), x, 2, where);
  if (!u) cs_fail ("a class's value as a condition that no conversion operator makes a bool", where);
  return u;
}
/* the conversion operator of x's class that C's own operator takes x through (C++'s built-in candidates, simplified: one
   operator not explicit, to a value C's operators take), or 0; more than one stops */
static struct cs_decl *cx_builtin_conv (struct cs_ex *x, struct node *where)
{
  struct cs_rec *r = cs_canon (x->t)->rec;
  struct cs_decl *f = 0;
  int oconst = (cs_quals (x->t) & Q_CONST) != 0;
  long i = 0;
  while (r && i < r->nmeth) {
    struct cs_decl *m = r->meth[i];
    i++;
    if (m->mkind != 1 || !m->conv || m->mexpl || (oconst && !m->mconst)) continue;
    if (!cs_is_scalar (cx_conv_result (m))) continue;
    if (f) cs_fail ("not yet: an operator on a class value with more than one conversion operator (C++'s built-in candidates)", where);
    f = m;
  }
  return f;
}
/* a switch's value: of a class, its conversion operator to an integer (one not explicit, as C's operators take it) */
static struct cs_ex *cx_int_conv (struct cs_ex *x, struct node *where)
{
  struct cs_decl *f;
  struct cs_ex *e;
  if (!T->cxx || !x->t || !cs_is_rec (x->t)) return x;
  f = cx_builtin_conv (x, where);
  if (!f || !cs_is_int (cx_conv_result (f))) cs_fail ("a switch on a class value that no conversion operator makes an integer", where);
  while (x->k == E_PAREN && x->nk) x = x->kid[0];
  e = cx_call_ex (x, f, 0, 0);
  e->src = where;
  if (cx_is_ref (e->t)) e = cx_deref (e);
  return e;
}
/* ---- scoped enums (Q14, the user's 1b 2a 3a of 2026-12-18): enum class Color's constants are named by it, Color::red
   (geo::Axis::y), under it by their own names; C++ converts a scoped enum's value to or from another type only by a cast
   (static cast), so csema checks that as g++ does ---- */
/* the scoped enum of t, or 0 */
static struct cs_rec *cx_scoped (struct cs_ty *t)
{
  struct cs_ty *c;
  if (!T->cxx || !t) return 0;
  c = cs_canon (t);
  if (c->k == TY_ENUM && c->rec && c->rec->scoped) return c->rec;
  return 0;
}
static void cx_scoped_fail (struct node *where)
{
  cs_fail ("a scoped enum's value converted without a cast (C++ refuses it: static cast)", where);
}
/* E::c, Plain::one: the constant of the enum r by its own name */
static struct cs_ex *cx_enum_named (struct cs_rec *r, struct node *nm, struct node *where)
{
  long i = 0;
  while (i < r->nenums) {
    struct cs_decl *d = r->enums[i];
    unsigned char *own = d->name;
    long q = 0, on = d->nlen;
    while (q + 1 < d->nlen) { if (d->name[q] == ':' && d->name[q + 1] == ':') { own = d->name + q + 2; on = d->nlen - q - 2; } q++; }
    if (cs_eqb (own, on, nm->text, nm->len)) return cs_ref (d);
    i++;
  }
  cs_fail ("no constant of that name in the enum", where);
  return 0;
}
/* C's own operator on an enum operand (no operator function took it, Q6): of a scoped enum only the comparisons of two
   values of it, the comma and & */
static void cx_scoped_op (unsigned char *sign, long slen, struct cs_ex **a, long na, struct node *where)
{
  long i = 0;
  int any = 0;
  while (i < na) { if (cx_scoped (a[i]->t)) any = 1; i++; }
  if (!any || same (sign, slen, ",") || (na == 1 && same (sign, slen, "&"))) return;
  if (na == 2 && (same (sign, slen, "==") || same (sign, slen, "!=") || same (sign, slen, "<") || same (sign, slen, ">")
                  || same (sign, slen, "<=") || same (sign, slen, ">=")) && cx_scoped (a[0]->t) == cx_scoped (a[1]->t)) return;
  cx_scoped_fail (where);
}
/* (cs_assign_conv's: an initialization, assignment, argument or return to or from a scoped enum of another type) */
static void cx_scoped_conv (struct cs_ty *lt, struct cs_ex *r)
{
  struct cs_rec *a = cx_scoped (lt), *b = cx_scoped (r->t);
  if (cx_zinit || a == b) return;
  if (a && cs_kind (r->t) == TY_ENUM && cs_canon (r->t)->rec == a) return;
  cx_scoped_fail (r->src);
}
/* ---- C++'s access (Q15, the user's (b) of 2026-12-18): a member that is not public has the mark private or protected
   first under its name (n: / private / int; step: / protected / const / int ...), a class is written struct (the marks
   show its default), a node friend last in the struct names its friends that the page has (friend / peek / Audit). csema
   checks each use as g++ does: a member that is not public is named only in its class's members and its friends' (a
   protected one the same: no class derives yet, M2); the marks and the friend node make no code (ttpc's cxxaccess.pl) */
/* 1 if what is read now may use r's members that are not public: in r's members (its methods, constructors and
   destructor, the values of its static data members, its own operator new and delete, its body), in a friend function
   of r (by its full name and parameters), in a member of a friend class, or a friend method */
/* (Q16) 1 if the class c is nested in r (at any depth) */
static int cx_within (struct cs_rec *c, struct cs_rec *r)
{
  while (c) { c = c->outer; if (c == r) return 1; }
  return 0;
}
static int cx_acc_in (struct cs_rec *r)
{
  struct cs_rec *c = T->cls;
  struct cs_decl *fn = T->fn;
  struct cs_friend *f = r->fr1;
  long k = 0;
  if (!c && fn && fn->cls) c = fn->cls;
  if (c == r || T->currec == r || T->accls == r) return 1;
  /* (Q16: a nested class is a member: its members' bodies, and its own, may name its class's private names) */
  if (cx_within (c, r) || cx_within (T->currec, r) || cx_within (T->accls, r)) return 1;
  while (fn && k < 4) { if (r->ops[k] == fn) return 1; k++; }
  while (f) {
    if (f->k == 2 && f->r && (f->r == c || f->r == T->currec || f->r == T->accls)) return 1;
    if (f->k == 1 && fn && !fn->cls && cs_eqb (f->name, f->nlen, fn->name, fn->nlen) && cx_same_ps (f->t, fn->t)) return 1;
    if (f->k == 3 && fn && fn->cls == f->r && f->d == fn) return 1;
    f = f->nxt;
  }
  return 0;
}
/* r's own name, the last part of its full name (io::Buf's Buf) */
static unsigned char *cx_rown (struct cs_rec *r, long *n)
{
  long k = r->tlen;
  while (k > 1 && !(r->tag[k - 1] == ':' && r->tag[k - 2] == ':')) k--;
  if (k <= 1) k = 0;
  *n = r->tlen - k;
  return r->tag + k;
}
/* stops where the member nm (ln bytes; what: 1 a constructor, 2 the destructor) of r of access acc may not be used here:
   'Counter::n' is private within this context, as g++ says */
static void cx_acc_check (struct cs_rec *r, int acc, unsigned char *nm, long ln, int what, struct node *where)
{
  struct cs_buf b;
  unsigned char *own;
  long on;
  if (!acc || !r || cx_acc_in (r)) return;
  /* (M2 Q18: a protected member, also in the members and friends of a class derived from r) */
  if (acc == 1) {
    struct cs_rec *c = T->cls ? T->cls : T->fn && T->fn->cls ? T->fn->cls : T->currec;
    while (c) { if (cx_derives (c, r)) return; c = c->outer; }
  }
  cs_b_init (&b);
  cs_b_byte (&b, '\'');
  if (r->tag) cs_b_bytes (&b, r->tag, r->tlen);
  cs_b_str (&b, "::");
  if (what) {
    own = cx_rown (r, &on);
    if (what == 2) cs_b_byte (&b, '~');
    cs_b_bytes (&b, own, on);
  } else cs_b_bytes (&b, nm, ln);
  cs_b_str (&b, "' is ");
  cs_b_str (&b, cs_pick (acc == 1, "protected", "private"));
  cs_b_str (&b, " within this context");
  cs_b_byte (&b, 0);
  cs_fail ((char *) b.p, where);
}
/* ---- C++ (M2 Q24, the user's (a) of 2026-12-20): base access and using-declarations in a class: csema's checks
   only (the mark private or protected in the base node; a using-declaration leaves nothing, a function it brings is
   named by its class, Counter::add) ---- */
/* the class the code read now belongs to (a method's, a class body's), for protected's rule */
static struct cs_rec *cx_ctx_cls (void) { return T->cls ? T->cls : T->fn && T->fn->cls ? T->fn->cls : T->currec; }
/* 1 if a member of r of access acc may be used here (cx_acc_check's rule) */
static int cx_acc_ok (struct cs_rec *r, int acc)
{
  struct cs_rec *c;
  if (!acc || !r || cx_acc_in (r)) return 1;
  if (acc == 1) { c = cx_ctx_cls (); while (c) { if (c == r || cx_derives (c, r)) return 1; c = c->outer; } }
  return 0;
}
/* the class of r's chain (r, its base, ...) that declares the member p (n bytes), or 0 (M2 Q21: r, else its bases' in
   their order) */
static struct cs_rec *cx_decl_cls (struct cs_rec *r, unsigned char *p, long n)
{
  struct cs_field *path[17];
  long np = 0;
  int k = 0;
  if (!r) return 0;
  if (cx_find_meth (r, p, n, 1) || cx_find_sdat (r, p, n) || cs_find_field (r, p, n, path, &np)) return r;
  if (cx_using_of (r, p, n)) return cx_using_of (r, p, n)->from;
  while (k < r->nbase) { struct cs_rec *d = cx_decl_cls (r->bases[k++], p, n); if (d) return d; }
  return 0;
}
/* M2 Q21: the index of r's base through which its member p (n bytes, r declares none) is found, -1 where none is; a
   name two bases have stops, as g++ (request for member 'x' is ambiguous) */
static int cx_name_k (struct cs_rec *r, unsigned char *p, long n, struct node *where)
{
  int k = 0, at = -1;
  struct cs_rec *dfirst = 0;
  while (r && k < r->nbase) {
    struct cs_rec *d = cx_decl_cls (r->bases[k], p, n);
    /* (Q22, batch 3: one subobject's member through two paths, a virtual base's: the first path's; a member of a
       class that derives from the other's class hides that one, dominance) */
    if (d && at >= 0 && d != dfirst && cx_derives (dfirst, d) && cx_base_count (r, d) == 1) d = 0;
    else if (d && at >= 0 && d != dfirst && cx_derives (d, dfirst) && cx_base_count (r, dfirst) == 1) { at = k; dfirst = d; d = 0; }
    else if (d && at >= 0 && d == dfirst && cx_base_count (r, d) == 1) d = 0;
    if (d && at >= 0 && d != dfirst) {
      struct cs_buf b;
      cs_b_init (&b);
      cs_b_str (&b, "request for member '");
      cs_b_bytes (&b, p, n);
      cs_b_str (&b, "' is ambiguous");
      cs_b_byte (&b, 0);
      cs_fail ((char *) b.p, where);
    }
    if (d && at >= 0) cs_fail ("not yet: a member of a class that is a base twice (Q22's virtual bases)", where);
    if (d) { at = k; dfirst = d; }
    k++;
  }
  return at;
}
/* r's using-declaration of the name p (n bytes), or 0 */
static struct cx_using *cx_using_of (struct cs_rec *r, unsigned char *p, long n)
{
  struct cx_using *u = r ? r->usings : 0;
  while (u && !cs_eqb (u->name, u->nlen, p, n)) u = u->nxt;
  return u;
}
/* a member nm (ln bytes) reached from the class c through its base: stops where c's base is private or protected and
   that is not used here: 'Counter::n' is inaccessible within this context (first: c is the class the member is named
   on), else is private (protected) within this context, as g++ says */
static void cx_hop_check (struct cs_rec *c, int k, int first, unsigned char *nm, long ln, struct node *where)
{
  struct cs_rec *d;
  struct cs_buf b;
  int acc;
  /* (M2 Q21: through c's base k) */
  if (cx_nohop || !c || k < 0 || k >= c->nbase) return;
  acc = c->baccs[k];
  if (!acc || cx_acc_ok (c, acc)) return;
  d = cx_decl_cls (c->bases[k], nm, ln);
  cs_b_init (&b);
  cs_b_byte (&b, '\'');
  if (d && d->tag) { cs_b_bytes (&b, d->tag, d->tlen); cs_b_str (&b, "::"); }
  cs_b_bytes (&b, nm, ln);
  cs_b_str (&b, "' is ");
  cs_b_str (&b, first ? "inaccessible" : acc == 1 ? "protected" : "private");
  cs_b_str (&b, " within this context");
  cs_b_byte (&b, 0);
  cs_fail ((char *) b.p, where);
}
/* a conversion of a from's object (or its address) to its base to's: stops where a base on the way is private or
   protected and that is not used here: 'Counter' is an inaccessible base of 'Stack', as g++ says */
static void cx_up_check (struct cs_rec *from, struct cs_rec *to, struct node *where)
{
  struct cs_rec *c = from;
  struct cs_buf b;
  int k = 0;
  if (cx_nohop) return;
  while (c && c != to) {
    /* (M2 Q21: the base on the way to to) */
    if (!cx_base_to (c, to, &k)) return;
    if (c->baccs[k] && !cx_acc_ok (c, c->baccs[k])) {
      cs_b_init (&b);
      cs_b_byte (&b, '\'');
      if (to->tag) cs_b_bytes (&b, to->tag, to->tlen);
      cs_b_str (&b, "' is an inaccessible base of '");
      if (from->tag) cs_b_bytes (&b, from->tag, from->tlen);
      cs_b_byte (&b, '\'');
      cs_b_byte (&b, 0);
      cs_fail ((char *) b.p, where);
    }
    c = c->bases[k];
  }
}
/* a member named through a using-declaration u of r: its access there (u's) */
static void cx_using_acc (struct cs_rec *r, struct cx_using *u, struct node *where)
{
  struct cs_buf b;
  if (cx_acc_ok (r, u->acc)) return;
  cs_b_init (&b);
  cs_b_byte (&b, '\'');
  if (u->from->tag) { cs_b_bytes (&b, u->from->tag, u->from->tlen); cs_b_str (&b, "::"); }
  cs_b_bytes (&b, u->name, u->nlen);
  cs_b_str (&b, "' is ");
  cs_b_str (&b, cs_pick (u->acc == 1, "protected", "private"));
  cs_b_str (&b, " within this context");
  cs_b_byte (&b, 0);
  cs_fail ((char *) b.p, where);
}
/* using Counter::add; in r's body (the node using holding its qualified name): the name brought from the base (its
   functions all), with the access of where it stands; 1 if m is one */
static int cx_using_member (struct node *m, struct cs_rec *r)
{
  struct node *q, *cq, *nm;
  struct cs_rec *b, *d, *c;
  struct cx_using *u;
  long k = 0, on;
  unsigned char *own;
  if (!cs_is (m, "using") || m->count != 1) return 0;
  q = m->kids[0];
  if (!cs_is (q, "::") || q->count < 2) cs_fail ("a using-declaration in a class of what is no base's member", m);
  cq = nd ("::");
  while (k < q->count - 1) { nd_add (cq, q->kids[k]); k++; }
  b = cx_names_rec (cq->count == 1 ? cq->kids[0] : cq);
  nm = q->kids[q->count - 1];
  if (!b || !cx_derives (r, b)) cs_fail ("a using-declaration of a member of a class that is no base (g++: is not a base of)", m);
  own = cx_rown (b, &on);
  if (cs_eqb (nm->text, nm->len, own, on)) cs_fail ("not yet: using Base::Base, the base's constructors inherited", m);
  d = cx_decl_cls (b, nm->text, nm->len);
  if (!d) cs_fail ("a using-declaration of a name the base has not (g++: has not been declared)", m);
  if (cx_using_of (r, nm->text, nm->len)) cs_fail ("a using-declaration of a name twice in a class", m);
  /* (a function brought is called by its class's name, so a virtual one would not reach its override: not yet) */
  k = 0;
  while (k < d->nmeth) {
    struct cs_decl *x = d->meth[k++];
    if (x->mkind == 1 && cs_eqb (x->name, x->nlen, nm->text, nm->len) && x->mvirt) cs_fail ("not yet: a using-declaration of a virtual function", m);
  }
  /* (the member must be usable here: its access in its class, the bases on the way) */
  {
    struct cs_decl *x = cx_find_meth (d, nm->text, nm->len, 1);
    struct cs_decl *s = cx_find_sdat (d, nm->text, nm->len);
    struct cs_field *path[17], *f;
    long np = 0;
    if (x) cx_acc_check (d, x->macc, nm->text, nm->len, 0, nm);
    else if (s) cx_acc_check (d, s->macc, nm->text, nm->len, 0, nm);
    else if ((f = cs_find_field (d, nm->text, nm->len, path, &np))) cx_acc_field (d, np ? path[0] : f, nm);
  }
  c = r;
  while (c && c != d) {
    int bk = cx_name_k (c, nm->text, nm->len, nm);
    if (bk < 0) break;
    if (c != r) cx_hop_check (c, bk, 0, nm->text, nm->len, nm);
    c = c->bases[bk];
  }
  u = alloc (sizeof (struct cx_using));
  u->name = nm->text;
  u->nlen = nm->len;
  u->from = d;
  u->in = r;
  u->acc = r->acc;
  u->where = m;
  u->nxt = r->usings;
  r->usings = u;
  return 1;
}
/* ---- C++ (M2 Q20, the user's (a) of 2026-12-20): virtual destructors, pure virtual functions, abstract classes ---- */
/* M2 Q21: the function that overrides m (a virtual function of class c, a base of x's) in x or a class between: the
   first on the way down from x (a destructor: x's own, as each class has one), m itself where none does */
static struct cs_decl *cx_over_of (struct cs_rec *x, struct cs_rec *c, struct cs_decl *m)
{
  long i = 0;
  int k = 0;
  struct cs_decl *own = 0;
  if (x == c) return m;
  if (m->mkind == 3) return 0;
  while (i < x->nmeth) {
    struct cs_decl *y = x->meth[i++];
    if (y->mkind == 1 && y->mvirt && cs_eqb (y->name, y->nlen, m->name, m->nlen) && y->mconst == m->mconst
        && cx_same_ps (cs_canon (y->t), cs_canon (m->t))) return y;
  }
  /* (Q22, batch 3: a path that reaches only c's own m goes on to the next: an override on another path to a virtual
     base dominates it, tui_status_window's do_scroll_vertical tui_noscroll_window's, not tui_nofocus_window's pure one) */
  while (k < x->nbase) {
    struct cs_rec *b = x->bases[k++];
    if (b == c || cx_derives (b, c)) { struct cs_decl *y = cx_over_of (b, c, m); if (y && y != m) return y; if (y) own = y; }
  }
  return own;
}
/* the first pure virtual function of c (or its bases) that nothing in r overrides, or 0 */
static struct cs_decl *cx_abstract_in (struct cs_rec *r, struct cs_rec *c)
{
  long i = 0;
  int k = 0;
  while (i < c->nmeth) {
    struct cs_decl *m = c->meth[i++];
    if (m->mvirt && m->mpure) {
      struct cs_decl *o = m->mkind == 3 ? (r == c ? m : 0) : cx_over_of (r, c, m);
      if (o && o->mpure) return o;
    }
  }
  while (k < c->nbase) { struct cs_decl *m = cx_abstract_in (r, c->bases[k++]); if (m) return m; }
  return 0;
}
/* r's pure virtual function that nothing in r overrides (r is abstract), or 0 (M2 Q21: in any of its bases) */
static struct cs_decl *cx_abstract (struct cs_rec *r)
{
  if (!r || !r->dyn) return 0;
  return cx_abstract_in (r, r);
}
/* an object of the type t made here (what: 0 a variable nm, 1 a field nm, 2 new's, 3 a temporary, 4 a parameter nm, 5 a
   function's result): stops where its class is abstract, as g++ does */
static void cx_abs_check (struct cs_ty *t, int what, unsigned char *nm, long ln, struct node *where)
{
  struct cs_ty *c = cs_canon (t);
  struct cs_buf b;
  struct cs_rec *r;
  while (c->k == TY_ARRAY) c = cs_canon (c->to);
  if (!(c->k == TY_STRUCT || c->k == TY_UNION) || !c->rec || !cx_abstract (c->rec)) return;
  r = c->rec;
  cs_b_init (&b);
  if (what == 2) cs_b_str (&b, "invalid new-expression of abstract class type '");
  else if (what == 3) cs_b_str (&b, "cannot allocate an object of abstract type '");
  else if (what == 5) cs_b_str (&b, "invalid abstract return type '");
  else {
    cs_b_str (&b, what == 0 ? "cannot declare variable '" : what == 1 ? "cannot declare field '" : "cannot declare parameter '");
    if (nm) cs_b_bytes (&b, nm, ln);
    cs_b_str (&b, "' to be of abstract type '");
  }
  if (r->tag) cs_b_bytes (&b, r->tag, r->tlen);
  cs_b_byte (&b, '\'');
  cs_b_byte (&b, 0);
  cs_fail ((char *) b.p, where);
}
/* the destructor d just declared in r (n its node: the marks virtual, override, final, = 0 after its ()): virtual where
   it says so or where a base's destructor is (C++'s own one too): an override takes its base's slots, a new one the
   next two (the destructor and the one that deletes, Itanium's D1 and D0, ttpc's); its class dynamic */
/* M2 Q21: the virtual destructor of b or of one of its bases (the first in their order), or 0 */
static struct cs_decl *cx_vdtor_in (struct cs_rec *b)
{
  struct cs_decl *m = cx_structor_of (b, 3);
  int k = 0;
  if (m && m->mvirt) return m;
  while (k < b->nbase) { m = cx_vdtor_in (b->bases[k++]); if (m) return m; }
  return 0;
}
static void cx_vdtor_decl (struct cs_rec *r, struct cs_decl *d, struct node *n)
{
  struct cs_rec *b = cs_prim (r);
  struct cs_decl *m = 0;
  int virt = 0, ovr = 0, fin = 0, pure = 0;
  long i = 2;
  while (n && i < n->count - 1) {
    struct node *k = n->kids[i++];
    if (cs_is (k, "virtual")) virt = 1;
    else if (cs_is (k, "override")) ovr = 1;
    else if (cs_is (k, "final")) fin = 1;
    else if (cs_is (k, "= 0")) pure = 1;
  }
  int prim = 1;
  while (b && !m) { m = cx_structor_of (b, 3); b = cs_prim (b); }
  if (m && !m->mvirt) m = 0;
  /* (M2 Q21: a later base's virtual destructor: this one is virtual too, in two new slots of the class's own vtable) */
  if (!m) {
    int bk = 0;
    while (!m && bk < r->nbase) { if (bk != r->pk || !cs_prim (r)) { m = cx_vdtor_in (r->bases[bk]); prim = 0; } bk++; }
    /* (Q22 (b): a virtual base's that the primary base has) */
    for (bk = 0; !m && bk < r->nvb; bk++) { m = cx_vdtor_in (r->vb[bk]); prim = 0; }
  }
  if (m) {
    if (m->mfinal) cs_fail ("an override of a final destructor (g++: overriding final function)", n);
    /* (its own name, ~Square: ttpc puts a destructor in its base's destructor's slots by the ~) */
    d->mvirt = 1;
    if (prim) d->vslot = m->vslot;
    else { d->vslot = r->nvirt; r->nvirt += 2; }
  } else if (virt) {
    d->mvirt = 1;
    d->vslot = r->nvirt;
    r->nvirt += 2;
  }
  if (ovr && !m) cs_fail ("a destructor marked override that overrides nothing (g++: marked 'override', but does not override)", n);
  if (fin && !d->mvirt) cs_fail ("a destructor marked final that is not virtual (g++: marked 'final', but is not virtual)", n);
  if (fin) d->mfinal = 1;
  if (pure) d->mpure = 1;
  if (d->mvirt && !r->dyn) {
    r->dyn = 1;
  }
}
/* a function or method d used here (a call's): its access */
static struct cs_ty *cx_conv_result (struct cs_decl *m);
static void cx_acc_fn (struct cs_decl *d, struct node *where)
{
  if (!d || !d->cls || !d->macc) return;
  if (d->mkind == 2 || d->mkind == 3) cx_acc_check (d->cls, d->macc, 0, 0, d->mkind == 2 ? 1 : 2, where);
  else if (d->conv) {
    /* (a conversion operator by its type: operator int) */
    struct cs_buf b;
    cs_b_init (&b);
    cs_b_str (&b, "operator ");
    cs_p_ty (&b, cx_conv_result (d), 1);
    cx_acc_check (d->cls, d->macc, b.p, b.n, 0, where);
  }
  else cx_acc_check (d->cls, d->macc, d->name, d->nlen, 0, where);
}
/* the destructor of an object of type t (an array's elements' too) that is made here: its access (a local's, a
   global's, a temporary's, delete's, new array's: g++ checks it where the object is made) */
static void cx_acc_dtor (struct cs_ty *t, struct node *where)
{
  struct cs_ty *c = cs_canon (t);
  while (c->k == TY_ARRAY) c = cs_canon (c->to);
  if ((c->k == TY_STRUCT || c->k == TY_UNION) && c->rec) { cx_usable_dtor (c->rec, where); cx_acc_fn (cx_structor_of (c->rec, 3), where); }
}
/* a field f of r named here (c.n, p->n): its access (a member of an anonymous member: that member's) */
static void cx_acc_field (struct cs_rec *r, struct cs_field *f, struct node *where)
{
  if (f && f->acc) cx_acc_check (r, f->acc, f->name, f->nlen, 0, where);
}
/* (no aggregate: a class with a field that is not public takes no list of values in braces, as g++ refuses it) */
static void cx_aggr_check (struct cs_ty *t, struct node *where)
{
  struct cs_ty *c = cs_canon (t);
  if (T->cxx && (c->k == TY_STRUCT || c->k == TY_UNION) && c->rec && c->rec->nonpub)
    cs_fail ("could not convert a brace-enclosed initializer list to a class with a private or protected field (it is no aggregate)", where);
}
/* r's body starts (n its specifier, struct or class): its members public, or private for a class */
static void cx_acc_begin (struct cs_rec *r, struct node *n)
{
  r->iscls = cs_is (n, "class") ? 1 : 0;
  r->acc = r->iscls ? 2 : 0;
  if (r->iscls && r->k == TY_UNION) cs_fail ("not yet: an access label in a union (question 15)", n);
}
static void cx_friend_add (struct cs_rec *r, int k, unsigned char *p, long n, struct cs_ty *t, struct cs_rec *cr, struct cs_decl *d, struct node *def)
{
  struct cs_friend *f = alloc (sizeof (struct cs_friend));
  f->k = k; f->name = p; f->nlen = n; f->t = t; f->r = cr; f->d = d; f->def = def;
  if (r->frl) r->frl->nxt = f; else r->fr1 = f;
  r->frl = f;
}
/* the newest binding of the name p (n) at a namespace's scope, if it is d's: hidden (kind 9), so that only
   argument-dependent lookup finds d (a friend function first declared in its class, cx_adl) */
static void cx_hide (unsigned char *p, long n, struct cs_decl *d)
{
  struct cs_bind *b = cs_lookup_b (p, n, 0);
  if (b && b->v == d && b->level == 0) b->ns = 9;
}
/* a member of r's body that is an access label (public:, private:, protected:) or a friend declaration: 1, read; else 0 */
static int cx_acc_item (struct node *m, struct cs_rec *r)
{
  struct node *x;
  struct cs_spec spc;
  struct cs_rec *sr = T->currec;
  long i = 1;
  if (cs_is (m, "public:") || cs_is (m, "private:") || cs_is (m, "protected:")) {
    if (r->k == TY_UNION) cs_fail ("not yet: an access label in a union (question 15)", m);
    r->acc = cs_is (m, "public:") ? 0 : cs_is (m, "protected:") ? 1 : 2;
    r->iscls |= 2;
    return 1;
  }
  if (!cs_is (m, "friend") || m->count != 1) return 0;
  if (r->k == TY_UNION) cs_fail ("not yet: a friend of a union (question 15)", m);
  if (T->fn || T->level > 0 || r->infn) cs_fail ("not yet: a friend of a class inside a function", m);
  if (!r->tag) cs_fail ("not yet: a friend of a class without a name", m);
  r->iscls |= 2;
  x = m->kids[0];
  T->currec = 0;
  if (cs_is (x, "fun def")) {
    struct cs_dinfo dinf;
    struct cs_ty *t;
    struct node *q = x->kids[1];
    unsigned char *full;
    long fl;
    while (q->count && !cs_is (q, "::")) q = q->kids[0];
    if (cs_is (q, "::")) cs_fail ("a friend function defined in a class by a qualified name", x);
    cs_type_of_specs (x->kids[0], &spc);
    dinf.name = 0; dinf.nlen = 0; dinf.ps = 0; dinf.np = 0; dinf.fn = 0; dinf.kr = 0; dinf.where = 0;
    T->dqual = 0; T->dconst = 0; T->dns = 0;
    t = cs_declarator (x->kids[1], spc.t, &dinf, &spc);
    T->dns = 0;
    if (cs_canon (t)->k != TY_FUNC) cs_fail ("a friend definition that is no function's", x);
    full = cs_ns_decl (dinf.name, dinf.nlen, &fl);
    cx_friend_add (r, 1, full, fl, t, 0, 0, x);
    T->currec = sr;
    return 1;
  }
  if (!cs_is (x, "decl")) cs_fail ("not yet: this friend declaration", m);
  /* (Q16: friend struct Iter;, a class its class or one around it declares: that one) */
  if (x->count == 1) {
    struct cs_rec *fr = cx_friend_cls (x->kids[0], r);
    if (fr) { cx_friend_add (r, 2, 0, 0, 0, fr, 0, 0); T->currec = sr; return 1; }
  }
  cs_type_of_specs (x->kids[0], &spc);
  if (x->count == 1) {
    /* (friend class Audit;: Audit as its name means it here, or a class it declares in the namespace) */
    struct cs_ty *c = cs_canon (spc.t);
    if ((c->k != TY_STRUCT && c->k != TY_UNION) || !c->rec) cs_fail ("a friend that is no class", m);
    cx_friend_add (r, 2, 0, 0, 0, c->rec, 0, 0);
    T->currec = sr;
    return 1;
  }
  while (i < x->count) {
    struct node *id = x->kids[i], *q = id->kids[0];
    struct cs_dinfo dinf;
    struct cs_ty *t;
    dinf.name = 0; dinf.nlen = 0; dinf.ps = 0; dinf.np = 0; dinf.fn = 0; dinf.kr = 0; dinf.where = 0;
    T->dqual = 0; T->dconst = 0; T->dns = 0;
    while (q->count && !cs_is (q, "::")) q = q->kids[0];
    t = cs_declarator (id->kids[0], spc.t, &dinf, &spc);
    T->dns = 0;
    if (cs_canon (t)->k != TY_FUNC) cs_fail ("a friend that is no function and no class", id);
    if (cs_is (q, "::")) {
      /* (friend int Audit::total (const Counter &);: a method of a class defined before) */
      struct cs_nsp *qs;
      struct cs_rec *cr;
      struct cs_decl *md;
      cs_qual_split (q, &qs, &cr);
      if (!cr) cs_fail ("not yet: a friend function named by its namespace", id);
      if (!cr->complete) cs_fail ("a friend method of a class not yet defined", id);
      cx_conv_canon (&dinf, t, q);
      md = cx_find_sig (cr, dinf.name, dinf.nlen, 1, t, T->dconst);
      if (!md) md = cx_find_sig (cr, 0, 0, 2, t, 0);
      if (!md) cs_fail ("a friend method its class does not declare", id);
      cx_friend_add (r, 3, dinf.name, dinf.nlen, t, cr, md, 0);
    } else {
      /* (friend int fr (C &);: the function of the namespace around the class; one it declares first only argument-dependent
         lookup finds, until the namespace declares it) */
      long fl;
      unsigned char *full = cs_ns_decl (dinf.name, dinf.nlen, &fl);
      struct cs_decl *old = cs_lookup (full, fl, 0), *d = 0;
      if (old && old->k == DK_FUNC) d = cx_overload_of (old, t);
      if (!d) {
        struct cs_decl *was;
        d = cs_declare_fn (full, fl, t, SC_NONE, &spc);
        was = cs_fn_was;
        d->sp = alloc (sizeof (struct cs_spec));
        *d->sp = spc;
        cx_fn_named (d, was, id);
        cx_hide (full, fl, d);
        r->hfr = 1;
      }
      cx_friend_add (r, 1, full, fl, t, 0, d, 0);
    }
    i++;
  }
  T->currec = sr;
  return 1;
}
/* (at r's end: its friend functions defined in it, read as the namespace's functions; one first declared there hidden
   from all but argument-dependent lookup) */
static void cx_friend_defs (struct cs_rec *r)
{
  struct cs_friend *f = r->fr1;
  while (f) {
    if (f->def) {
      struct cs_rec *sr = T->currec, *scls = T->cls;
      struct cs_decl *old = cs_lookup (f->name, f->nlen, 0), *m = 0;
      struct cs_bind *b;
      if (old && old->k == DK_FUNC) m = cx_overload_of (old, f->t);
      T->currec = 0;
      T->cls = 0;
      cs_fundef (f->def);
      T->currec = sr;
      T->cls = scls;
      b = cs_lookup_b (f->name, f->nlen, 0);
      if (!b || !b->v) cs_fail ("a friend function's definition csema lost", f->def);
      f->d = b->v;
      if (!m) { cx_hide (f->name, f->nlen, f->d); r->hfr = 1; }
    }
    f = f->nxt;
  }
}
/* (cx_adl's: the friend functions of the class r named p that only argument-dependent lookup finds) */
static void cx_adl_friends (struct cs_rec *r, unsigned char *p, long n, struct node *where)
{
  struct cs_friend *f = r->hfr ? r->fr1 : 0;
  while (f) {
    if (f->k == 1 && f->d) {
      long k = f->nlen;
      while (k > 1 && !(f->name[k - 1] == ':' && f->name[k - 2] == ':')) k--;
      if (k <= 1) k = 0;
      if (cs_eqb (f->name + k, f->nlen - k, p, n)) cx_adl_n = cx_add_fn (cx_adl_c, cx_adl_n, f->d, where);
    }
    f = f->nxt;
  }
}

/* ---- nested types (Q16, the user's "b 2" of 2026-12-18): a class, struct, union or enum declared in a class is its
   member, named by its class's full name and its own (List::Node, List::Kind, nested in nested List::Node::Part), every
   use by that name; under its class among its members where the class declares it (cl), ttpc moves it to the page by that
   name; an unscoped enum's constants named through it (List::Kind::big) as a scoped one's; a member type (typedef, using
   X = T) leaves nothing: it is the type it names, as C's typedef ---- */
/* r declared in the class read now (where its specifier): its class, its access there */
static void cx_nested (struct cs_rec *r, struct node *where)
{
  struct cs_rec *o = T->currec;
  if (o->k == TY_UNION) cs_fail ("not yet: a type declared inside a union (question 16)", where);
  if (T->fn || o->infn) cs_fail ("not yet: a type declared inside a class of a function's (question 16)", where);
  r->outer = o;
  r->racc = o->acc;
  o->hasnest = 1;
  /* (its place among its class's members: where the class declares it, also one defined outside, struct List::Iter) */
  r->inlisted = 1;
  cs_inner_add (o, r, 0);
}
/* a nested type r named here (List::Impl): g++'s stop where it is not public and its class's members are not read */
static void cx_acc_type (struct cs_rec *r, struct node *where)
{
  struct cs_buf b;
  if (!r || !r->outer || !r->racc || cx_acc_in (r->outer)) return;
  cs_b_init (&b);
  cs_b_byte (&b, '\'');
  cs_b_str (&b, cs_pick (r->k == TY_ENUM, "enum", cs_pick (r->k == TY_UNION, "union", cs_pick (r->iscls & 1, "class", "struct"))));
  cs_b_byte (&b, ' ');
  cs_b_bytes (&b, r->tag, r->tlen);
  cs_b_str (&b, "' is ");
  cs_b_str (&b, cs_pick (r->racc == 1, "protected", "private"));
  cs_b_str (&b, " within this context");
  cs_b_byte (&b, 0);
  cs_fail ((char *) b.p, where);
}
/* a class's member type or enumerator d named by its class (List::size_type, List::big): its access (an enumerator's, its
   enum's) */
static void cx_acc_decl (struct cs_decl *d, struct node *where)
{
  if (d->k == DK_TYPEDEF && d->cls && d->macc) {
    long k = d->nlen;
    while (k > 1 && !(d->name[k - 1] == ':' && d->name[k - 2] == ':')) k--;
    cx_acc_check (d->cls, d->macc, d->name + k, d->nlen - k, 0, where);
  }
  if (d->k == DK_ENUMC && d->t && cs_canon (d->t)->k == TY_ENUM && cs_canon (d->t)->rec) cx_acc_type (cs_canon (d->t)->rec, where);
}
/* (friend struct Iter;: the class of that name the class r or one it is nested in declares, or 0) */
static struct cs_rec *cx_friend_cls (struct node *specs, struct cs_rec *r)
{
  long i = 0;
  while (i < specs->count) {
    struct node *w = specs->kids[i];
    if ((cs_is (w, "struct") || cs_is (w, "class") || cs_is (w, "union")) && w->count == 1 && w->kids[0]->count == 0) {
      struct cs_bind *b = cs_cls_look (r, w->kids[0]->text, w->kids[0]->len, 1);
      return b ? b->v : 0;
    }
    i++;
  }
  return 0;
}
/* a member type of r, typedef T X; or using X = T; (m its declaration): X bound by its full name (List::size_type) as a
   typedef of T, its access r's now; 1 if m is one */
static int cx_member_type (struct node *m, struct cs_rec *r)
{
  struct cs_spec spc;
  long i = 1, j = 0;
  int td = 0;
  if (cs_is (m, "using =") && m->count == 2) {
    struct cs_ty *t = cs_type_of_name (m->kids[1]);
    struct node *nm = m->kids[0];
    struct cs_decl *d = alloc (sizeof (struct cs_decl));
    long l;
    if (!r->tag) cs_fail ("not yet: a member type of a class without a name", m);
    d->k = DK_TYPEDEF;
    d->name = cs_clscat (r, nm->text, nm->len, &l);
    d->nlen = l;
    d->t = t;
    d->cls = r;
    d->macc = r->acc;
    cs_bind (d->name, d->nlen, 0, d);
    r->hasnest = 1;
    return 1;
  }
  if (!cs_is (m, "decl") || !m->count) return 0;
  while (j < m->kids[0]->count) { if (m->kids[0]->kids[j]->count == 0 && cs_is (m->kids[0]->kids[j], "typedef")) td = 1; j++; }
  if (!td) return 0;
  if (!r->tag) cs_fail ("not yet: a member type of a class without a name", m);
  if (r->k == TY_UNION) cs_fail ("not yet: a member type of a union (question 16)", m);
  cs_type_of_specs (m->kids[0], &spc);
  if (spc.defined_rec) cs_fail ("not yet: a typedef in a class that names a class without a name (question 16)", m);
  while (i < m->count) {
    struct node *id = m->kids[i];
    struct cs_dinfo dinf;
    struct cs_decl *d = alloc (sizeof (struct cs_decl));
    struct cs_ty *t;
    long l;
    dinf.name = 0; dinf.nlen = 0; dinf.ps = 0; dinf.np = 0; dinf.fn = 0; dinf.kr = 0; dinf.where = 0;
    T->dqual = 0; T->dconst = 0; T->dns = 0;
    t = cs_declarator (id->kids[0], spc.t, &dinf, &spc);
    if (!dinf.name) cs_fail ("a member type without a name", id);
    d->k = DK_TYPEDEF;
    d->name = cs_clscat (r, dinf.name, dinf.nlen, &l);
    d->nlen = l;
    d->t = t;
    d->algn = spc.algn;
    d->cls = r;
    d->macc = r->acc;
    cs_bind (d->name, d->nlen, 0, d);
    r->hasnest = 1;
    i++;
  }
  return 1;
}

/* ---- C++ (Q17, the user's "1b 2a 3b 4a" of 2026-12-19): auto, static_assert, constexpr, if constexpr ----
   (1b) auto is the word auto where the type is: ttpc finds the type from the value (a local's: s: / auto / L / 0, a
   function's result from its returns); csema finds it too (C++'s rules) and stops where C++ does. (2a) a static_assert
   leaves nothing: csema evaluates it in the target's terms and stops as g++ ("static assertion failed: N is 9"). (3b) the
   mark constexpr first under the name of a constexpr variable, function or method; where C++ needs a constant (an array's
   count, a case, an enum's value, a static_assert, a constexpr variable's value) csema evaluates the calls of constexpr
   functions itself (cx_ce_*) and writes the value; a call elsewhere stays a call. (4a) if constexpr: only the branch its
   condition takes is read and written. */

/* a value C++ types bool or char but the C layer writes as an int (a comparison, !, &&, ||, a character, true): ttpc
   would find int for it */
static int cx_auto_cint (struct cs_ex *e)
{
  while (e->k == E_PAREN && e->nk) e = e->kid[0];
  if (e->k == E_BIN && (same (e->name, e->nlen, "<") || same (e->name, e->nlen, ">") || same (e->name, e->nlen, "<=") || same (e->name, e->nlen, ">=")
                        || same (e->name, e->nlen, "==") || same (e->name, e->nlen, "!=") || same (e->name, e->nlen, "&&") || same (e->name, e->nlen, "||"))) return 2;
  if (e->k == E_UN && same (e->name, e->nlen, "!")) return 2;
  if (e->k == E_CHR || e->k == E_TRAIT) return 1;
  return 0;
}
/* the type auto finds for the value e (an rvalue): C++'s, bool for a comparison (csema types it int, as C); a class's
   only for a variable's (rec) */
static struct cs_ty *cx_auto_dty (struct cs_ex *e, struct node *where, int rec)
{
  struct cs_ty *t = cs_unqual (e->t);
  if (cx_auto_cint (e) == 2) t = cs_basic (TY_BOOL);
  if (cs_is_rec (t) && !rec) cs_fail ("not yet: a function's auto result of a class, struct or union", where);
  if (cs_kind (t) == TY_ARRAY || cs_kind (t) == TY_FUNC) cs_fail ("not yet: auto of an array or a function", where);
  if (cs_is_complex (t) || cs_kind (t) == TY_VECTOR) cs_fail ("not yet: auto of a complex or vector value", where);
  return t;
}
/* e as the value auto takes: in a cast to t where ttpc would find another type for it (int for a comparison or a character) */
static struct cs_ex *cx_auto_typed (struct cs_ex *e, struct cs_ty *t)
{
  struct cs_ex *c;
  if (!cx_auto_cint (e) || cs_kind (t) == TY_INT) return e;
  /* (an integral cast, written cast u8 for bool: the value is 0 or 1 already) */
  c = cs_mk1 (E_CAST, t, 0, e);
  c->op = CK_INTEGRALCAST;
  return c;
}
/* auto at a variable's declaration (Q17's 1b and its follow-ups, the user's (a) of 2026-12-20): alone or under *, & or
   && (auto &first, const auto *p, auto &&r), a local's, a global's or a static's, with its value (= v, (v) or {v}) */
static void cx_auto_check (struct cs_spec *spc, struct cs_ty *t, int where, struct node *init, struct node *cargs, struct node *id)
{
  struct cs_ty *c = cs_canon (t);
  int k = 0;
  (void) where;
  while (c->k == TY_PTR && k < 8) { if (c->ref && k) cs_fail ("not yet: auto under a reference inside its declarator (auto &*p)", id); c = cs_canon (c->to); k++; }
  if (!c->isauto) cs_fail ("not yet: auto with [] or () in its declarator, or under more than 7 *, & or &&", id);
  if (spc->sc == SC_EXTERN) cs_fail ("not yet: an extern variable declared with auto", id);
  if (spc->thr & 1) cs_fail ("not yet: a thread-local variable declared with auto", id);
  if (!init && !cargs) cs_fail ("an auto variable declared without its value (g++: has no initializer)", id);
  if (init && (cs_is (init, "{}") || cs_is (init, "{"))) cs_fail ("not yet: auto with its value in braces after = (auto y = {1, 2} is a std::initializer_list: with the library)", id);
  if (cargs && cargs->count != 1) cs_fail ("not yet: auto x (a, b)", id);
}
/* auto's place p (under *s) matched with the type a: the type that makes, a's own qualifiers kept, p's added */
static struct cs_ty *cx_auto_match (struct cs_ty *p, struct cs_ty *a, struct node *where, int ptr)
{
  struct cs_ty *pc = cs_canon (p), *ac = cs_canon (a);
  if (pc->isauto) {
    if (!ptr && (ac->k == TY_FUNC || ac->k == TY_ARRAY)) cs_fail ("not yet: a reference to a function or an array (auto &)", where);
    if (cs_is_complex (a) || ac->k == TY_VECTOR) cs_fail ("not yet: auto of a complex or vector value", where);
    return cs_qual (a, cs_quals (p));
  }
  if (pc->k == TY_PTR && !pc->ref) {
    if (ac->k != TY_PTR || ac->ref) cs_fail ("unable to deduce auto * from a value that is no address (g++)", where);
    return cs_qual (cs_ptr_to (cx_auto_match (pc->to, ac->to, where, 1)), cs_quals (p));
  }
  cs_fail ("not yet: auto under a reference inside its declarator", where);
  return 0;
}
/* the type of d, a variable declared with auto (t its declared type), from its value: init's (or cargs' one) read now,
   kept in cx_auto_pre for what builds d's value; the words of *, & and && over auto (from auto out) noted for cl. auto
   alone: the value's type as an rvalue's (bool for a comparison; a class's too: p: / auto / make_pt / 1 / 2); under *:
   the address's matched (const auto *p = &origin: const Pt *); under &: the object's (auto &first = table[0]: int &);
   under && of an lvalue: its lvalue reference, else the value's && */
/* 1 if e names d */
static int cx_auto_names (struct cs_ex *e, struct cs_decl *d)
{
  long i = 0;
  if (!e) return 0;
  if (e->k == E_REF && e->d == d) return 1;
  while (i < e->nk) { if (cx_auto_names (e->kid[i], d)) return 1; i++; }
  return 0;
}
static struct cs_ty *cx_auto_decl (struct cs_decl *d, struct cs_ty *t, struct node **init, struct node **cargs, struct node *where)
{
  struct cs_ty *c = cs_canon (t), *dt;
  struct cs_ex *e;
  int k = 0, i;
  if (!*init) { *init = (*cargs)->kids[0]; *cargs = 0; }
  while (c->k == TY_PTR) { d->cxaw[k++] = c->ref == 1 ? 2 : c->ref == 2 ? 3 : 1; c = cs_canon (c->to); }
  i = 0;
  while (i < k / 2) { unsigned char w = d->cxaw[i]; d->cxaw[i] = d->cxaw[k - 1 - i]; d->cxaw[k - 1 - i] = w; i++; }
  d->cxak = k;
  e = cs_ex_of (*init);
  if (cx_auto_names (e, d)) cs_fail ("use of a variable before deduction of auto (its own value names it)", *init);
  if (!e->t || cs_is_void (e->t)) cs_fail ("an auto variable of a void value", *init);
  if (!k) {
    /* (a class's object: as the class's own declaration would take it, cx_decl_ctor or C's copy) */
    if (cs_is_rec (e->t)) { dt = cs_unqual (e->t); cx_auto_pre = cx_class_with (dt, 0) ? e : cs_assign_conv (dt, e); return cs_qual (dt, cs_quals (t)); }
    e = cs_rv (e);
    dt = cx_auto_dty (e, *init, 1);
    cx_auto_pre = cx_auto_typed (e, dt);
    return cs_qual (dt, cs_quals (t));
  }
  if (cx_is_ref (t)) {
    int rk = cs_canon (t)->ref;
    struct cs_ty *p = cs_canon (t)->to, *in, *r;
    if (rk == 2 && cs_canon (p)->isauto && !cs_quals (p) && e->lv) { in = e->t; rk = 1; }
    else in = cx_auto_match (p, e->t, *init, 0);
    cx_auto_pre = e;
    r = cs_ptr_to (in);
    r->ref = rk;
    return cs_qual (r, cs_quals (t));
  }
  e = cs_rv (e);
  dt = cx_auto_match (t, e->t, *init, 0);
  cx_auto_pre = cs_assign_conv (cs_unqual (dt), e);
  return dt;
}
/* a return of the function read now, its result auto: the first return gives the type, each other the same (e 0: a
   return without a value, void) */
static struct cs_ex *cx_auto_ret (struct cs_ex *e, struct node *where)
{
  struct cs_ty *dt, *ft = cs_canon (T->fn->t);
  if (e) { e = cs_rv (e); dt = cx_auto_dty (e, where, 0); } else dt = cs_basic (TY_VOID);
  if (!T->fnded) {
    T->fnded = 1;
    ft->to = dt;
    T->fnret = dt;
  } else if (!cs_same_ty (cs_unqual (cs_canon (dt)), cs_unqual (cs_canon (T->fnret)))) cs_fail ("inconsistent deduction for auto return type (returns of different types)", where);
  if (e) e = cx_auto_typed (e, dt);
  return e;
}
/* a call of a function whose result is auto before a return gave its type (C++: used before its deduction) */
static void cx_auto_used (struct cs_ty *ft, struct node *where)
{
  if (ft->k == TY_FUNC && ft->to && cs_canon (ft->to)->isauto) cs_fail ("use of a function before deduction of 'auto' (its result is auto, called before a return gives its type)", where);
}

/* ---- constexpr: csema's evaluation of what calls constexpr functions, where C++ needs a constant (in the target's
   terms: cs_wrap cuts each value to its type). A value is a number or an object of a class of numbers (its fields' values
   in their order) or an object's address (this) ---- */
struct cx_cv { int k; long long v; struct cs_rec *rec; struct cx_cv *f; long nf; struct cx_cv *to; };
/* (k: 1 a number v, 2 an object of rec (f, nf), 3 the address of the object to) */
struct cx_cvar { struct cs_decl *d; unsigned char *name; long nlen; struct cx_cv *v; struct cx_cvar *nxt; };
struct cx_cframe { struct cx_cvar *vars; struct cx_cv *thisp; struct cs_decl *thisd; struct cx_cv ret; };
static struct cx_cframe *CXF;
static long cx_ce_depth, cx_ce_steps;
static int cx_ce_ex (struct cs_ex *e, struct cx_cv *out);
static struct cx_cv *cx_ce_new (void) { return alloc (sizeof (struct cx_cv)); }
/* the index of field f in r (its fields in order), or -1 */
static long cx_ce_fidx (struct cs_rec *r, struct cs_field *f)
{
  struct cs_field *g = r->first;
  long i = 0;
  while (g) { if (g == f) return i; g = g->nxt; i++; }
  return -1;
}
static long cx_ce_nfields (struct cs_rec *r) { struct cs_field *g = r->first; long i = 0; while (g) { g = g->nxt; i++; } return i; }
/* a copy of v (an object's fields copied) */
static void cx_ce_copy (struct cx_cv *to, struct cx_cv *v)
{
  long i = 0;
  *to = *v;
  if (v->k != 2) return;
  to->f = alloc ((v->nf + 1) * sizeof (struct cx_cv));
  while (i < v->nf) { cx_ce_copy (&to->f[i], &v->f[i]); i++; }
}
/* the object of class type t that the initializer e (a list, a value of t) makes */
static int cx_ce_obj (struct cs_ty *t, struct cs_ex *e, struct cx_cv *out)
{
  struct cs_ty *c = cs_canon (t);
  struct cs_field *g;
  long i = 0;
  while (e->k == E_PAREN && e->nk) e = e->kid[0];
  if (c->k != TY_STRUCT || !c->rec) return 0;
  if (e->k != E_INIT) return cx_ce_ex (e, out) && out->k == 2;
  out->k = 2;
  out->rec = c->rec;
  out->nf = cx_ce_nfields (c->rec);
  out->f = alloc ((out->nf + 1) * sizeof (struct cx_cv));
  if (e->nk != out->nf) return 0;
  g = c->rec->first;
  while (g) {
    struct cs_ex *x = e->kid[i];
    if (g->width >= 0) return 0;
    if (cs_is_rec (g->t)) { if (!cx_ce_obj (g->t, x, &out->f[i])) return 0; }
    else if (x->k == E_IVI) { out->f[i].k = 1; out->f[i].v = 0; }
    else if (!cs_is_int (g->t) || !cx_ce_ex (x, &out->f[i]) || out->f[i].k != 1) return 0;
    g = g->nxt;
    i++;
  }
  return 1;
}
/* the storage of a name in the call evaluated now (a parameter by its name, a local by its declaration), or 0 */
static struct cx_cv *cx_ce_var (struct cs_decl *d)
{
  struct cx_cvar *x;
  if (!CXF) return 0;
  x = CXF->vars;
  while (x) {
    if (x->d == d) return x->v;
    if (d->k == DK_PARAM && !x->d && cs_eqb (x->name, x->nlen, d->name, d->nlen)) return x->v;
    x = x->nxt;
  }
  return 0;
}
static void cx_ce_bind (struct cs_decl *d, unsigned char *name, long nlen, struct cx_cv *v)
{
  struct cx_cvar *x = alloc (sizeof (struct cx_cvar));
  x->d = d;
  x->name = name;
  x->nlen = nlen;
  x->v = v;
  x->nxt = CXF->vars;
  CXF->vars = x;
}
/* the storage an lvalue e names, or 0 (what is no constant) */
static struct cx_cv *cx_ce_place (struct cs_ex *e)
{
  struct cx_cv *b;
  while ((e->k == E_PAREN || e->k == E_CONST) && e->nk) e = e->kid[0];
  if (e->k == E_REF && e->d) {
    struct cs_decl *d = e->d;
    struct cx_cv *v = cx_ce_var (d);
    if (v) return v;
    /* (a constexpr or const variable outside the call: its value) */
    if (d->k == DK_VAR && d->init && (cs_quals (d->t) & Q_CONST) && !(cs_quals (d->t) & Q_VOLATILE)) {
      v = cx_ce_new ();
      if (cs_is_rec (d->t)) { if (!cx_ce_obj (d->t, d->init, v)) return 0; }
      else if (!cx_ce_ex (d->init, v)) return 0;
      if (v->k == 1) v->v = cs_wrap (v->v, d->t);
      return v;
    }
    return 0;
  }
  if (e->k == E_MEM && e->fd && e->nk) {
    long i;
    if (e->arrow) {
      struct cx_cv p;
      if (!cx_ce_ex (e->kid[0], &p) || p.k != 3) return 0;
      b = p.to;
    } else b = cx_ce_place (e->kid[0]);
    if (!b || b->k != 2) return 0;
    i = cx_ce_fidx (b->rec, e->fd);
    if (i < 0 || i >= b->nf) return 0;
    return &b->f[i];
  }
  if (e->k == E_UN && same (e->name, e->nlen, "*") && e->nk) {
    struct cx_cv p;
    if (!cx_ce_ex (e->kid[0], &p) || p.k != 3) return 0;
    return p.to;
  }
  if ((e->k == E_ICE || e->k == E_CAST) && e->op == CK_NOOP && e->nk) return cx_ce_place (e->kid[0]);
  return 0;
}
static int cx_ce_st (struct cs_st *s);
static struct cs_st *cx_ce_seek;   /* a switch's case (or default) sought: the statements before it are passed over */
/* the case of the switch body s that takes v (its default if none, else 0); *dflt the default found so far */
static struct cs_st *cx_ce_case (struct cs_st *s, long long v, struct cs_st **dflt, int *bad)
{
  long i = 0;
  struct cs_st *r;
  if (!s || *bad) return 0;
  if (s->k == S_SWITCH) return 0;
  if (s->k == S_CASE) {
    long long lo = 0, hi = 0;
    if (!s->e || !cs_eval (s->e, &lo)) { *bad = 1; return 0; }
    hi = lo;
    if (s->e2 && !cs_eval (s->e2, &hi)) { *bad = 1; return 0; }
    if (v >= lo && v <= hi) return s;
    return cx_ce_case (s->a, v, dflt, bad);
  }
  if (s->k == S_DEFAULT) { *dflt = s; return cx_ce_case (s->a, v, dflt, bad); }
  if (s->k == S_LABEL) return cx_ce_case (s->a, v, dflt, bad);
  if (s->k == S_BLOCK) {
    while (i < s->nk) { r = cx_ce_case (s->kid[i], v, dflt, bad); if (r) return r; i++; }
    return 0;
  }
  /* (a case inside another statement, Duff's device: not one csema works out) */
  if (s->k == S_IF || s->k == S_WHILE || s->k == S_DO || s->k == S_FOR) {
    struct cs_st *dwas = *dflt;
    if (cx_ce_case (s->a, v, dflt, bad) || cx_ce_case (s->b, v, dflt, bad) || *dflt != dwas) *bad = 1;
  }
  return 0;
}
/* an object of the class type t not built yet: its fields not set (k 0) */
static int cx_ce_blank (struct cs_ty *t, struct cx_cv *o)
{
  struct cs_ty *c = cs_canon (t);
  if (c->k != TY_STRUCT || !c->rec) return 0;
  o->k = 2;
  o->rec = c->rec;
  o->nf = cx_ce_nfields (c->rec);
  o->f = alloc ((o->nf + 1) * sizeof (struct cx_cv));
  return 1;
}
/* the call of d, a constexpr function, method or constructor, with the arguments a (na), on the object thisp (0 none):
   its arguments' values, then its body in a frame of its own; a constructor's out is 0 */
static int cx_ce_run (struct cs_decl *d, struct cs_ex **a, long na, struct cx_cv *thisp, struct cs_ty *rt, struct cx_cv *out)
{
  struct cx_cframe fr, *saved = CXF;
  struct cx_cv *args;
  long i = 0, r;
  if (cx_ce_depth >= 512) cs_fail ("a constexpr evaluation deeper than 512 calls", 0);
  args = alloc ((na + 1) * sizeof (struct cx_cv));
  while (i < na) { if (!cx_ce_ex (a[i], &args[i])) return 0; i++; }
  fr.vars = 0;
  fr.thisp = thisp;
  fr.thisd = d->thisd;
  fr.ret.k = 0;
  CXF = &fr;
  i = 0;
  while (i < d->np && i < na) {
    struct cx_cv *v = cx_ce_new ();
    cx_ce_copy (v, &args[i]);
    if (d->ps[i].name) cx_ce_bind (0, d->ps[i].name, d->ps[i].nlen, v);
    i++;
  }
  cx_ce_depth++;
  r = cx_ce_st (d->body);
  cx_ce_depth--;
  CXF = saved;
  if (d->mkind == 2) {
    if (r < 0 || r == 1) return 0;
    out->k = 1;
    out->v = 0;
    return 1;
  }
  if (r != 1 || !fr.ret.k) return 0;
  cx_ce_copy (out, &fr.ret);
  if (out->k == 1) out->v = cs_wrap (out->v, rt);
  return 1;
}
/* a call of a constexpr function or method (a constructor's on a field, as a constructor's list builds it) */
static int cx_ce_call_in (struct cs_ex *e, struct cx_cv *out)
{
  struct cs_ex *f = e->kid[0], *obj = 0;
  struct cs_decl *d;
  struct cx_cv *thisp = 0;
  while ((f->k == E_ICE || f->k == E_PAREN) && f->nk) f = f->kid[0];
  if (f->k == E_REF) d = f->d;
  else if (f->k == E_MEM && f->d && f->nk) { d = f->d; obj = f->kid[0]; }
  else return 0;
  if (!d || d->k != DK_FUNC || !d->cexpr || !d->body || d->mkind > 2 || (d->mkind == 2 && !obj)) return 0;
  if (obj && d->mkind == 2) {
    /* (a constructor on an object not built yet: a field in a constructor's list) */
    if (f->arrow) { struct cx_cv p; if (!cx_ce_ex (obj, &p) || p.k != 3) return 0; thisp = p.to; }
    else thisp = cx_ce_place (obj);
    if (!thisp || !cx_ce_blank (obj->t, thisp)) return 0;
  } else if (obj && !d->mstatic) {
    if (f->arrow) { struct cx_cv p; if (!cx_ce_ex (obj, &p) || p.k != 3) return 0; thisp = p.to; }
    else { thisp = cx_ce_place (obj); if (!thisp) { thisp = cx_ce_new (); if (!cx_ce_ex (obj, thisp)) return 0; } }
    if (thisp->k != 2) return 0;
  }
  return cx_ce_run (d, e->kid + 1, e->nk - 1, thisp, e->t, out);
}
/* a class value its constexpr constructor builds (Pt (1, 2)): the object */
static int cx_ce_construct (struct cs_ex *e, struct cx_cv *out)
{
  struct cs_decl *c = e->d;
  struct cx_cv *o = cx_ce_new (), z;
  if (!c || c->k != DK_FUNC || !c->cexpr || !c->body || c->mkind != 2 || !cx_ce_blank (e->t, o)) return 0;
  if (!cx_ce_run (c, e->kid, e->nk, o, e->t, &z)) return 0;
  cx_ce_copy (out, o);
  return 1;
}
/* a number's operator */
static int cx_ce_arith (unsigned char *o, long n, long long a, long long b, int uns, struct cs_ty *t, long long *v)
{
  if (same (o, n, "+")) *v = (long long) ((unsigned long long) a + (unsigned long long) b);
  else if (same (o, n, "-")) *v = (long long) ((unsigned long long) a - (unsigned long long) b);
  else if (same (o, n, "*")) *v = (long long) ((unsigned long long) a * (unsigned long long) b);
  else if (same (o, n, "/") || same (o, n, "%")) {
    int isdiv = o[0] == '/';
    if (b == 0) return 0;
    if (uns && isdiv) *v = (long long) ((unsigned long long) a / (unsigned long long) b);
    else if (uns) *v = (long long) ((unsigned long long) a % (unsigned long long) b);
    else if (b == -1 && isdiv) *v = (long long) ((unsigned long long) 0 - (unsigned long long) a);
    else if (b == -1) *v = 0;
    else if (isdiv) *v = a / b;
    else *v = a % b;
  }
  else if (same (o, n, "<<")) { if (b < 0 || b >= 64) return 0; *v = (long long) ((unsigned long long) a << b); }
  else if (same (o, n, ">>")) {
    if (b < 0 || b >= 64) return 0;
    if (uns) *v = (long long) ((unsigned long long) a >> b);
    else if (a < 0) *v = ~((~a) >> b);
    else *v = a >> b;
  }
  else if (same (o, n, "&")) *v = a & b;
  else if (same (o, n, "|")) *v = a | b;
  else if (same (o, n, "^")) *v = a ^ b;
  else if (same (o, n, "==")) { *v = a == b; return 1; }
  else if (same (o, n, "!=")) { *v = a != b; return 1; }
  else if (uns) {
    unsigned long long x = a, y = b;
    if (same (o, n, "<")) *v = x < y; else if (same (o, n, ">")) *v = x > y; else if (same (o, n, "<=")) *v = x <= y; else if (same (o, n, ">=")) *v = x >= y; else return 0;
    return 1;
  }
  else if (same (o, n, "<")) { *v = a < b; return 1; }
  else if (same (o, n, ">")) { *v = a > b; return 1; }
  else if (same (o, n, "<=")) { *v = a <= b; return 1; }
  else if (same (o, n, ">=")) { *v = a >= b; return 1; }
  else return 0;
  *v = cs_wrap (*v, t);
  return 1;
}
/* the value of e in the call evaluated now (0: no constant) */
static int cx_ce_ex (struct cs_ex *e, struct cx_cv *out)
{
  long long a, b;
  struct cx_cv x, y;
  struct cx_cv *p;
  cx_ce_steps++;
  if (cx_ce_steps > 10000000) cs_fail ("a constexpr evaluation of more than 10000000 steps", 0);
  out->k = 1;
  out->v = 0;
  if ((e->k == E_PAREN || e->k == E_CONST) && e->nk) return cx_ce_ex (e->kid[0], out);
  if (e->k == E_ICE || e->k == E_CAST) {
    if (e->op == CK_LVALUETORVALUE) {
      struct cs_ex *k = e->kid[0];
      while (k->k == E_PAREN && k->nk) k = k->kid[0];
      /* (this, the object's address) */
      if (k->k == E_REF && k->d && CXF && CXF->thisd && k->d == CXF->thisd) { if (!CXF->thisp) return 0; out->k = 3; out->to = CXF->thisp; return 1; }
      p = cx_ce_place (e->kid[0]);
      if (!p) { if (cs_is_int (e->t) && cs_eval (e, &a)) { out->v = a; return 1; } return 0; }
      if (!p->k) return 0;
      cx_ce_copy (out, p);
      return 1;
    }
    if (e->op == CK_TOVOID) { if (!cx_ce_ex (e->kid[0], out)) return 0; out->k = 1; out->v = 0; return 1; }
    if (!cx_ce_ex (e->kid[0], out)) return 0;
    if (out->k != 1) return e->op == CK_NOOP;
    if (e->op == CK_INTEGRALTOBOOLEAN) { out->v = out->v != 0; return 1; }
    if (cs_is_int (e->t)) { out->v = cs_wrap (out->v, e->t); return 1; }
    return 0;
  }
  if (e->k == E_REF && e->d && CXF && CXF->thisd && e->d == CXF->thisd) {
    if (!CXF->thisp) return 0;
    out->k = 3;
    out->to = CXF->thisp;
    return 1;
  }
  if (e->k == E_REF && e->d && (e->d->k == DK_PARAM || cx_ce_var (e->d))) {
    p = cx_ce_var (e->d);
    if (!p || !p->k) return 0;
    cx_ce_copy (out, p);
    return 1;
  }
  if (e->k == E_MEM && e->fd) { p = cx_ce_place (e); if (!p || !p->k) return 0; cx_ce_copy (out, p); return 1; }
  if (e->k == E_CALL) return cx_ce_call_in (e, out);
  if (e->k == E_CONSTRUCT) return cx_ce_construct (e, out);
  if (e->k == E_COND && e->nk == 3) { if (!cx_ce_ex (e->kid[0], &x) || x.k != 1) return 0; return cx_ce_ex (e->kid[x.v ? 1 : 2], out); }
  if (e->k == E_UN && e->nk) {
    unsigned char *o = e->name;
    long n = e->nlen;
    if (same (o, n, "&")) {
      p = cx_ce_place (e->kid[0]);
      if (!p || p->k != 2) return 0;
      out->k = 3;
      out->to = p;
      return 1;
    }
    if (same (o, n, "*")) { p = cx_ce_place (e); if (!p) return 0; cx_ce_copy (out, p); return 1; }
    if (same (o, n, "++") || same (o, n, "--") || same (o, n, "post++") || same (o, n, "post--")) {
      p = cx_ce_place (e->kid[0]);
      if (!p || p->k != 1 || !cs_is_int (e->t)) return 0;
      a = p->v;
      if (o[n - 1] == '+') p->v = cs_wrap (a + 1, e->t); else p->v = cs_wrap (a - 1, e->t);
      if (o[0] == 'p') out->v = a; else out->v = p->v;
      return 1;
    }
    if (same (o, n, "__extension__")) return cx_ce_ex (e->kid[0], out);
    if (!cx_ce_ex (e->kid[0], &x) || x.k != 1) return 0;
    if (same (o, n, "-")) out->v = cs_wrap ((long long) ((unsigned long long) 0 - (unsigned long long) x.v), e->t);
    else if (same (o, n, "+")) out->v = x.v;
    else if (same (o, n, "~")) out->v = cs_wrap (~x.v, e->t);
    else if (same (o, n, "!")) out->v = x.v == 0;
    else return 0;
    return 1;
  }
  if (e->k == E_BIN && e->nk == 2) {
    unsigned char *o = e->name;
    long n = e->nlen;
    if (same (o, n, "=")) {
      p = cx_ce_place (e->kid[0]);
      if (!p || !cx_ce_ex (e->kid[1], &y)) return 0;
      cx_ce_copy (p, &y);
      if (p->k == 1) p->v = cs_wrap (p->v, e->kid[0]->t);
      cx_ce_copy (out, p);
      return 1;
    }
    if (same (o, n, "&&") || same (o, n, "||")) {
      int isand = o[0] == '&';
      if (!cx_ce_ex (e->kid[0], &x) || x.k != 1) return 0;
      if (isand && !x.v) { out->v = 0; return 1; }
      if (!isand && x.v) { out->v = 1; return 1; }
      if (!cx_ce_ex (e->kid[1], &y) || y.k != 1) return 0;
      out->v = y.v != 0;
      return 1;
    }
    if (same (o, n, ",")) { if (!cx_ce_ex (e->kid[0], &x)) return 0; return cx_ce_ex (e->kid[1], out); }
    if (!cx_ce_ex (e->kid[0], &x) || !cx_ce_ex (e->kid[1], &y) || x.k != 1 || y.k != 1) return 0;
    if (cs_is_ptr (e->kid[0]->t) || cs_is_flt (e->kid[0]->t) || cs_is_flt (e->kid[1]->t)) return 0;
    return cx_ce_arith (o, n, x.v, y.v, !cs_is_signed (e->kid[0]->t), e->t, &out->v);
  }
  if (e->k == E_CASS && e->nk == 2) {
    struct cs_ty *ct = e->resty;
    p = cx_ce_place (e->kid[0]);
    if (!p || p->k != 1 || !cx_ce_ex (e->kid[1], &y) || y.k != 1) return 0;
    if (!ct) ct = e->lhsty;
    if (!ct || !cs_is_int (ct) || !cs_is_int (e->kid[0]->t)) return 0;
    a = cs_wrap (p->v, ct);
    b = y.v;
    if (!cx_ce_arith (e->name, e->nlen - 1, a, b, !cs_is_signed (ct), ct, &a)) return 0;
    p->v = cs_wrap (a, e->kid[0]->t);
    out->v = p->v;
    return 1;
  }
  /* (a number, a character, sizeof, an enumerator, a const variable outside the call: csema's own) */
  if (cs_is_int (e->t) && cs_eval (e, &a)) { out->v = a; return 1; }
  return 0;
}
/* a statement of the call evaluated now: 0 on, 1 returned (its value in the frame), 2 break, 3 continue, -1 no constant */
static int cx_ce_st (struct cs_st *s)
{
  struct cx_cv x;
  long i = 0;
  int r;
  struct cx_cvar *mark;
  if (!s) return 0;
  cx_ce_steps++;
  if (cx_ce_seek) {
    /* (passing over the statements before the case sought) */
    if (s == cx_ce_seek) { cx_ce_seek = 0; return cx_ce_st (s->a); }
    if (s->k == S_CASE || s->k == S_DEFAULT || s->k == S_LABEL) return cx_ce_st (s->a);
    if (s->k != S_BLOCK) return 0;
  }
  switch (s->k) {
  case S_NULL: return 0;
  case S_CASE: case S_DEFAULT: case S_LABEL: return cx_ce_st (s->a);
  case S_SWITCH: {
    struct cs_st *dflt = 0, *to;
    int bad = 0;
    if (!cx_ce_ex (s->e, &x) || x.k != 1) return -1;
    to = cx_ce_case (s->a, x.v, &dflt, &bad);
    if (bad) return -1;
    if (!to) to = dflt;
    if (!to) return 0;
    cx_ce_seek = to;
    r = cx_ce_st (s->a);
    cx_ce_seek = 0;
    if (r == 2) return 0;
    return r;
  }
  case S_BLOCK:
    mark = CXF->vars;
    while (i < s->nk) { r = cx_ce_st (s->kid[i]); if (r) { CXF->vars = mark; return r; } i++; }
    CXF->vars = mark;
    return 0;
  case S_EXPR: return cx_ce_ex (s->e, &x) ? 0 : -1;
  case S_DECL: {
    struct cs_dl *l = s->dl;
    while (l) {
      if (l->kind == 0 && l->d && l->d->k == DK_VAR) {
        struct cs_decl *d = l->d;
        struct cx_cv *v = cx_ce_new ();
        if (d->sc == SC_STATIC || d->sc == SC_EXTERN) return -1;
        if (cs_is_rec (d->t)) { if (!d->init || !cx_ce_obj (d->t, d->init, v)) return -1; }
        else if (d->init) { if (!cx_ce_ex (d->init, v)) return -1; if (v->k == 1) v->v = cs_wrap (v->v, d->t); }
        else { v->k = 1; v->v = 0; }
        cx_ce_bind (d, 0, 0, v);
      } else if (l->kind == 0) return -1;
      l = l->nxt;
    }
    return 0;
  }
  case S_RETURN:
    if (!s->e) return -1;
    if (!cx_ce_ex (s->e, &CXF->ret)) return -1;
    return 1;
  case S_IF:
    if (!cx_ce_ex (s->e, &x) || x.k != 1) return -1;
    if (x.v) return cx_ce_st (s->a);
    return cx_ce_st (s->b);
  case S_WHILE:
    for (;;) {
      if (!cx_ce_ex (s->e, &x) || x.k != 1) return -1;
      if (!x.v) return 0;
      r = cx_ce_st (s->a);
      if (r == 2) return 0;
      if (r == 1 || r < 0) return r;
    }
  case S_DO:
    for (;;) {
      r = cx_ce_st (s->a);
      if (r == 2) return 0;
      if (r == 1 || r < 0) return r;
      if (!cx_ce_ex (s->e, &x) || x.k != 1) return -1;
      if (!x.v) return 0;
    }
  case S_FOR:
    mark = CXF->vars;
    if (s->a) { r = cx_ce_st (s->a); if (r) { CXF->vars = mark; return -1; } }
    else if (s->e && !cx_ce_ex (s->e, &x)) { CXF->vars = mark; return -1; }
    for (;;) {
      if (s->e2) { if (!cx_ce_ex (s->e2, &x) || x.k != 1) { CXF->vars = mark; return -1; } if (!x.v) break; }
      r = cx_ce_st (s->b);
      if (r == 2) break;
      if (r == 1 || r < 0) { CXF->vars = mark; return r; }
      if (s->e3 && !cx_ce_ex (s->e3, &x)) { CXF->vars = mark; return -1; }
    }
    CXF->vars = mark;
    return 0;
  case S_BREAK: return 2;
  case S_CONTINUE: return 3;
  }
  return -1;
}
/* cs_eval's call where a constant is needed: a constexpr function's or method's value (a number) */
static int cx_ce_call (struct cs_ex *e, long long *v)
{
  struct cx_cv out;
  long saved = cx_ce_steps;
  if (!CXF) cx_ce_steps = 0;
  if (!cx_ce_call_in (e, &out) || out.k != 1) { if (!CXF) cx_ce_steps = saved; return 0; }
  *v = out.v;
  return 1;
}
/* cs_eval's member of a constexpr object (origin.x), a number */
static int cx_ce_mem (struct cs_ex *e, long long *v)
{
  struct cx_cv *p = cx_ce_place (e);
  if (!p || p->k != 1) return 0;
  *v = p->v;
  return 1;
}
/* 1 if e calls a function (C++ needs csema's value for it where a constant is needed: ttpc calls no function there) */
static int cx_ce_hascall (struct cs_ex *e)
{
  long i = 0;
  if (!e) return 0;
  if (e->k == E_CALL) return 1;
  if (e->k == E_MEM && !e->fd) return 1;
  while (i < e->nk) { if (cx_ce_hascall (e->kid[i])) return 1; i++; }
  return 0;
}
/* the number n of type t, as a literal */
static struct cs_ex *cx_ce_lit (long long n, struct cs_ty *t)
{
  struct cs_ex *l = cs_mk (E_INT, cs_unqual (t), 0);
  l->val = cs_wrap (n, t);
  l->isval = 1;
  return l;
}
/* where C++ needs a constant (a case): x's value if x calls a function (or names a member of an object), else x */
static struct cs_ex *cx_ce_fold (struct cs_ex *x, struct node *where)
{
  long long v = 0;
  int ok;
  if (!T->cxx || !cx_ce_hascall (x)) return x;
  T->cexok++;
  ok = cs_eval (x, &v);
  T->cexok--;
  if (!ok) cs_fail ("a value C++ needs as a constant that is none (or not yet one csema works out)", where);
  return cx_ce_lit (v, x->t);
}
/* each number of an object's initializer that calls a function, as its value */
static void cx_ce_fold_init (struct cs_ex *e, struct node *where)
{
  long i = 0;
  while (i < e->nk) {
    struct cs_ex *x = e->kid[i];
    if (x->k == E_INIT) cx_ce_fold_init (x, where);
    else if (cs_is_int (x->t)) e->kid[i] = cx_ce_fold (x, where);
    else if (cx_ce_hascall (x)) cs_fail ("not yet: a constexpr object's value that calls a function, of a type not an integer's", where);
    i++;
  }
}
/* the value of d, a constexpr variable: a number worked out (N: / constexpr / int / 9); an object's list with its numbers
   worked out; any other value only where it calls nothing */
static struct cs_ex *cx_cexpr_value (struct cs_decl *d, struct cs_ex *e, struct node *where)
{
  long long v = 0;
  int ok;
  struct cs_ex *x = e;
  while (x->k == E_PAREN && x->nk) x = x->kid[0];
  if (x->k == E_CONSTRUCT) cs_fail ("not yet: a constexpr object built by a constructor (Q17)", where);
  if (x->k == E_INIT) { cx_ce_fold_init (x, where); return e; }
  if (cs_is_int (d->t)) {
    T->cexok++;
    ok = cs_eval (e, &v);
    T->cexok--;
    if (!ok) cs_fail ("the value of a constexpr variable that is no constant (or not yet one csema works out)", where);
    /* (an enum's constant keeps its name where it calls nothing) */
    if (cs_kind (d->t) == TY_ENUM && !cx_ce_hascall (e)) return e;
    if (cs_kind (d->t) == TY_ENUM) return cx_ce_lit (v, cs_enum_int (d->t));
    return cx_ce_lit (v, d->t);
  }
  if (cx_ce_hascall (e)) cs_fail ("not yet: a constexpr variable's value that calls a function, of a type not an integer's", where);
  return e;
}
/* the items of the object v (of the class t) as an initializer list: its fields' numbers, in their order */
static struct cs_ex *cx_ce_init (struct cx_cv *v, struct cs_ty *t, struct node *where)
{
  struct cs_ty *c = cs_canon (t);
  struct cs_ex *il = cs_mk (E_INIT, cs_unqual (t), 0);
  struct cs_field *g = c->rec->first;
  long i = 0;
  while (g) {
    struct cx_cv *f = &v->f[i];
    if (g->width >= 0) cs_fail ("not yet: a constexpr object of a class with a bit-field, built by its constructor", where);
    if (!f->k) cs_fail ("a constexpr object whose constructor leaves a field without its value (g++: must be initialized)", where);
    if (f->k == 2 && cs_is_rec (g->t)) cs_add (il, cx_ce_init (f, g->t, where));
    else if (f->k == 1 && cs_is_int (g->t)) cs_add (il, cx_ce_lit (f->v, g->t));
    else cs_fail ("not yet: a constexpr object built by its constructor with a field csema does not work out (an address, a floating value)", where);
    g = g->nxt;
    i++;
  }
  return il;
}
/* (Q17's follow-ups, the user's (a) of 2026-12-20) a constexpr object of a class with a constructor: csema runs the
   constructor while compiling and writes its fields' values under the mark fields (origin: / constexpr / Pt / fields / 2 /
   2): no constructor's call at run time; its members are constants csema knows (origin.x). Its value an object of the
   class (a class value, a call) is worked out the same way */
static struct cs_ex *cx_cexpr_ctor (struct cs_decl *d, struct node *init, struct node *cargs, struct node *where)
{
  struct cs_rec *r = cx_class_with (d->t, 0);
  struct cs_ex *x;
  struct cx_cv v;
  long saved = cx_ce_steps;
  int ok;
  if (cx_structor_of (r, 3)) cs_fail ("a constexpr object of a class with a destructor (g++: not a literal type)", where);
  if (cargs || !init) {
    long na = cargs ? cargs->count : 0;
    struct cs_ex **xs = cx_args_of (cargs ? cargs->kids : 0, na);
    struct cs_decl *c = cx_pick_ctor (r, xs, na, where, 0);
    x = cs_mk (E_CONSTRUCT, cs_unqual (d->t), 0);
    x->d = c;
    x->kid = cx_ctor_args (c, xs, &na, where);
    x->nk = na;
    x->room = na + 1;
    x->src = where;
  } else {
    if (cs_is (init, "{}") || cs_is (init, "{")) cs_fail ("not yet: a constexpr object of a class with a constructor initialized in braces", where);
    x = cx_auto_pre ? cx_auto_pre : cs_ex_of (init);
    cx_auto_pre = 0;
    if (!cs_is_rec (x->t) || cs_canon (x->t)->rec != r) cs_fail ("not yet: a constexpr object of a class built from a value of another type", where);
  }
  if (!CXF) cx_ce_steps = 0;
  T->cexok++;
  ok = cx_ce_ex (x, &v);
  T->cexok--;
  cx_ce_steps = saved;
  if (!ok || v.k != 2) cs_fail ("the value of a constexpr variable that is no constant (or not yet one csema works out)", where);
  d->cfields = 1;
  d->ctor = 0;
  d->ncargs = 0;
  return cx_ce_init (&v, d->t, where);
}
/* a write (=, op=, ++, --) to a constexpr variable or a member of one: g++'s error */
static void cx_ce_write (struct cs_ex *l, struct node *where)
{
  struct cs_buf b;
  int mem = 0;
  while ((l->k == E_MEM && !l->arrow) || l->k == E_PAREN) { if (!l->nk) return; if (l->k == E_MEM) mem = 1; l = l->kid[0]; }
  if (!(l->k == E_REF && l->d && l->d->cexpr && l->d->k == DK_VAR)) return;
  /* (g++'s words: assignment of read-only variable 'N', increment of read-only location ...) */
  cs_b_init (&b);
  if (cs_is (where, "++") || cs_is (where, "post ++")) cs_b_str (&b, "increment");
  else if (cs_is (where, "--") || cs_is (where, "post --")) cs_b_str (&b, "decrement");
  else cs_b_str (&b, "assignment");
  cs_b_str (&b, " of read-only ");
  if (mem) cs_b_str (&b, "location in the constexpr '"); else cs_b_str (&b, "variable '");
  cs_b_bytes (&b, l->d->name, l->d->nlen);
  cs_b_str (&b, "'");
  cs_b_byte (&b, 0);
  cs_fail ((char *) b.p, 0);
}
/* (2a) a static_assert: its condition in the target's terms; false stops as g++ does (C: where csema works it out) */
static void cx_static_assert (struct cs_ex *c, struct cs_ex *msg, struct node *where)
{
  long long v = 0;
  int ok;
  struct cs_buf b;
  (void) msg;
  T->cexok++;
  ok = cs_eval (c, &v);
  T->cexok--;
  if (!ok) {
    if (T->cxx) cs_fail ("a static_assert whose condition is no constant (or not yet one csema works out)", where);
    return;
  }
  if (v) return;
  cs_b_init (&b);
  cs_b_str (&b, "static assertion failed");
  if (where->count > 1) {
    struct node *m = where->kids[1];
    long i = 0, n = m->count;
    if (n == 0) n = 1;
    cs_b_str (&b, ": ");
    while (i < n) {
      struct node *k = m;
      long a = 0, z;
      if (m->count) k = m->kids[i];
      z = k->len;
      while (a < z && k->text[a] != '"') a++;
      if (a < z) a++;
      if (z > a && k->text[z - 1] == '"') z--;
      if (z > a) cs_b_bytes (&b, k->text + a, z - a);
      i++;
    }
  }
  cs_b_byte (&b, 0);
  cs_fail ((char *) b.p, 0);
}
/* (4a) if constexpr: its condition a constant; the branch it takes read, the other left out */
static struct cs_st *cx_if_constexpr (struct node *n)
{
  struct cs_ex *c = cs_cond_of (n->kids[0]);
  long long v = 0;
  int ok;
  T->cexok++;
  ok = cs_eval (c, &v);
  T->cexok--;
  if (!ok) cs_fail ("an if constexpr whose condition is no constant (or not yet one csema works out)", n->kids[0]);
  if (v) return cs_stmt (n->kids[1]);
  if (n->count > 2) return cs_stmt (n->kids[2]);
  return cs_st_new (S_NULL, n);
}
