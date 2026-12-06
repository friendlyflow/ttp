/* Copyright (C) 2026 Nico Verrijdt
   This file is part of ttp. It is free software: you can redistribute it
   and/or modify it under the terms of the GNU General Public License as
   published by the Free Software Foundation, version 3 of the License.
   It comes with no warranty. See the file LICENSE for the full text.  */

/* cx_c.c (in cs.c): C++'s classes (lane A-cxx, M1), as the user chose them: a method is a child of its
   struct, its body there (also one defined outside its class, S::get), a member named alone inside a
   method is this object's, a method is called as a path (s / get / .) (Q1, 2026-12-05) */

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
/* the key of a method among the C layer's functions: its class's tag, ::, its name (never written in a tree) */
static char *cx_key (struct cs_rec *r, unsigned char *p, long n)
{
  struct cs_buf b;
  cs_b_init (&b);
  cs_b_bytes (&b, r->tag, r->tlen);
  cs_b_str (&b, "::");
  cs_b_bytes (&b, p, n);
  cs_b_byte (&b, 0);
  return (char *) b.p;
}
/* a method declared or defined in r's body, or defined outside it (defn: its fun def) */
static struct cs_decl *cx_method_of (struct cs_rec *r, struct cs_spec *spc, struct cs_ty *t, struct cs_dinfo *dinf, struct node *defn, struct node *where)
{
  struct cs_decl *d = cx_find_meth (r, dinf->name, dinf->nlen, 1);
  if (spc->sc == SC_STATIC) cs_fail ("not yet: a static method (question 13)", where);
  if (spc->istypedef) cs_fail ("not yet: a typedef in a class", where);
  if (d) {
    if (!cs_compatible (d->t, t) || d->mconst != T->dconst) cs_fail ("not yet: two methods of one name (overloading, question 5)", where);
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
    d->mkey = cx_key (r, dinf->name, dinf->nlen);
    d->sp = alloc (sizeof (struct cs_spec));
    *d->sp = *spc;
    cx_add_meth (r, d);
  }
  if (defn) { d->mdef = defn; d->ps = dinf->ps; d->np = dinf->np; d->off = c_off_of (dinf->where); d->inl = spc->inl; }
  return d;
}
/* a C++ member of r: a method's definition or declaration (or, later, a constructor or the destructor);
   0 for what cs_member_decl takes (fields) */
static int cx_member (struct node *m, struct cs_rec *r)
{
  struct cs_spec spc;
  struct cs_dinfo dinf;
  struct cs_ty *t;
  if (cs_is (m, "ctor") || cs_is (m, "dtor")) cs_fail ("not yet: constructors and destructors in csema (M1, next)", m);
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
    while (cs_is (dd, "( )") && dd->count) dd = dd->kids[dd->count - 1];
    if (cs_is (dd, "()") || cs_is (dd, "() const")) {
      cs_type_of_specs (m->kids[0], &spc);
      dinf.name = 0; dinf.nlen = 0; dinf.ps = 0; dinf.np = 0; dinf.fn = 0; dinf.kr = 0; dinf.where = 0;
      T->dqual = 0; T->dconst = 0;
      t = cs_declarator (id->kids[0], spc.t, &dinf, &spc);
      if (cs_canon (t)->k == TY_FUNC) { cx_method_of (r, &spc, t, &dinf, 0, id); return 1; }
    }
  }
  return 0;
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
  long m = cs_scope_in (), i = 0;
  th->k = DK_PARAM;
  th->name = (unsigned char *) "this";
  th->nlen = 4;
  th->t = cs_ptr_to (d->mconst ? cs_qual (ct, Q_CONST) : ct);
  cs_bind (th->name, th->nlen, 0, th);
  d->thisd = th;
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
  T->labels = 0;
  T->labcount = 0;
  T->depth++;
  d->body = cs_stmt (body);
  T->depth--;
  T->fn = sfn;
  T->cls = scls;
  T->fnret = sret;
  T->labels = slab;
  T->labcount = slc;
  cs_scope_out (m);
  cs_top_add (TOP_FN, d, 0, n, 0);
}
/* the class is complete: the bodies of the methods defined in it */
static void cx_class_done (struct cs_rec *r)
{
  long i = 0;
  while (i < r->nmeth) {
    struct cs_decl *d = r->meth[i];
    if (d->mdef && !d->body) cx_method_body (d);
    i++;
  }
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
  cs_type_of_specs (n->kids[0], &spc);
  dinf.name = 0; dinf.nlen = 0; dinf.ps = 0; dinf.np = 0; dinf.fn = 0; dinf.kr = 0; dinf.where = 0;
  T->dqual = 0; T->dconst = 0;
  t = cs_declarator (n->kids[1], spc.t, &dinf, &spc);
  r = cs_lookup (q->kids[0]->text, q->kids[0]->len, 1);
  if (!r || !r->complete) cs_fail ("a method of no class", q->kids[0]);
  if (!cx_find_meth (r, dinf.name, dinf.nlen, 1)) cs_fail ("a method its class does not declare", q->kids[1]);
  d = cx_method_of (r, &spc, t, &dinf, n, q);
  cx_method_body (d);
  return 1;
}
/* a method named on an object: an E_MEM of the method's function type, its d the method */
static struct cs_ex *cx_method_ref (struct cs_ex *b, int arrow, struct cs_rec *r, struct node *nm)
{
  struct cs_decl *d = cx_find_meth (r, nm->text, nm->len, 1);
  struct cs_ex *m;
  if (!d) return 0;
  m = cs_mk1 (E_MEM, d->t, 0, b);
  m->name = d->name;
  m->nlen = d->nlen;
  m->d = d;
  m->arrow = arrow;
  return m;
}
/* a name inside a method that is a member of its class (no local or parameter has it): this object's
   field or method, written bare; 0 if the class has none of that name */
static struct cs_ex *cx_member_named (struct node *n)
{
  struct cs_field *path[17], *f;
  struct cs_rec *r = T->cls;
  struct cs_bind *b = cs_lookup_b (n->text, n->len, 0);
  struct cs_ex *th, *e, *x;
  long np = 0;
  if (!r || !T->fn || !T->fn->thisd) return 0;
  if (b && b->level > 0) return 0;
  th = cs_rv (cs_ref (T->fn->thisd));
  e = cx_method_ref (th, 1, r, n);
  if (e) { e->bare = 1; return e; }
  f = cs_find_field (r, n->text, n->len, path, &np);
  if (!f) return 0;
  e = cs_member_of (th, 1, n);
  x = e;
  while (x->k == E_MEM && x->nk && x->kid[0] != th) x = x->kid[0];
  x->bare = 1;
  return e;
}
