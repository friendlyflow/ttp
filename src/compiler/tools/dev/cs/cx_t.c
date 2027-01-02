/* Copyright (C) 2026 Nico Verrijdt
   This file is part of ttp. It is free software: you can redistribute it
   and/or modify it under the terms of the GNU General Public License as
   published by the Free Software Foundation, version 3 of the License.
   It comes with no warranty. See the file LICENSE for the full text.  */

/* cx_t.c (in cs.c): C++'s class templates and their instances (M3 step 3, the user's answers of 2026-12-30). A class
   template of a namespace's scope is kept with its parameters and its definition; a use of it with arguments
   (Box<int>) makes its instance: a class like any other, named as C++ spells it with ff's type words and the trailing
   arguments equal to their defaults left out (Box<const char * pointer>, Ring<short, 3>, Holder<int>), its parameters
   its member types and constants, its body read where the template stands (none of the names of the place of its use:
   the scope's blocks are set aside while it is read). Its fields, constructors, destructor and virtual functions are
   made at once; a method of its own is made only where it is used (the unit's end, cx_inst_finish), so one that does
   not compile for the arguments is no error unless it is used. The same instance in two units is one class, as any
   class of one definition */
struct cx_targ { struct cs_ty *t; long long v; int isval; };
struct cx_tmpl {
  unsigned char *name; long nlen;       /* its full name (ns::Box), bound so (kind 4) */
  unsigned char *own; long olen;        /* its own name (Box) */
  struct node *params;                  /* its parameters: the declaration's that has their defaults */
  struct node *spec;                    /* its definition: struct, class or union, its name, its { */
  struct cs_nsp *nsp; int unnamed;      /* the namespace it is declared in */
  int k;                                /* TY_STRUCT or TY_UNION */
  int partial;                          /* it has partial specialisations (step 5) */
  int explicit;                         /* (cx_explicit_spec) an explicit specialisation read as the instance */
  struct node **defs; long ndefs, roomdefs;
  struct node *alias;                   /* an alias template's type (template <class T> using P = T *) */   /* its members defined outside it (template <class T> T Box<T>::get ...) */
  struct cs_rec *inst1;                 /* its instances, the newest first (cs_rec's instnext) */
};
/* where an instance is read: the blocks' names of where it is used set aside (their bindings, the chains' first ones)
   and the reading's own state, put back after */
struct cx_ctx {
  long hid0, nhid, ctxbase, ndirs;
  int level, unnamed, exdepth, inenum, alone, fnauto, fnded, cexok, nsw, dconst;
  struct cs_decl *fn; struct cs_ty *fnret; struct node *fnnode, *dqual, *cur_specs;
  struct cs_rec *currec, *cls, *accls;
  struct cs_nsp *nsp, *dns, *dforce;
  struct cs_lab *labels, *labcount;
};
static void cx_ctx_in (struct cx_ctx *c, struct cs_nsp *nsp, int unnamed)
{
  long i = T->nundo;
  while (i > T->ctxbase && T->undo[i - 1]->level > 0) i--;
  c->hid0 = i;
  c->nhid = T->nundo - i;
  i = T->nundo;
  while (i > c->hid0) {
    struct cs_bind *b = T->undo[--i];
    long h = cs_hash (b->p, b->n);
    if (T->tab[h] != b) cs_fail ("a block's name that is not the first of its chain (an instance's reading)", 0);
    T->tab[h] = b->nxt;
  }
  c->ctxbase = T->ctxbase; c->ndirs = T->ndirs;
  c->level = T->level; c->unnamed = T->unnamed; c->exdepth = T->exdepth; c->inenum = T->inenum; c->alone = T->alone;
  c->fnauto = T->fnauto; c->fnded = T->fnded; c->cexok = T->cexok; c->nsw = T->nsw; c->dconst = T->dconst;
  c->fn = T->fn; c->fnret = T->fnret; c->fnnode = T->fnnode; c->dqual = T->dqual; c->cur_specs = T->cur_specs;
  c->currec = T->currec; c->cls = T->cls; c->accls = T->accls;
  c->nsp = T->nsp; c->dns = T->dns; c->dforce = T->dforce;
  c->labels = T->labels; c->labcount = T->labcount;
  T->ctxbase = T->nundo;
  /* (the using-directives of a namespace's scope stay, a block's go) */
  while (T->ndirs && T->dirs[T->ndirs - 1].level > 0) T->ndirs--;
  T->level = 0; T->unnamed = unnamed; T->exdepth = 0; T->inenum = 0; T->alone = 0;
  T->fnauto = 0; T->fnded = 0; T->cexok = 0; T->nsw = 0; T->dconst = 0;
  T->fn = 0; T->fnret = 0; T->fnnode = 0; T->dqual = 0; T->cur_specs = 0;
  T->currec = 0; T->cls = 0; T->accls = 0;
  T->nsp = nsp ? nsp : T->nsglob; T->dns = 0; T->dforce = 0;
  T->labels = 0; T->labcount = 0;
  T->perm++;
}
static void cx_ctx_out (struct cx_ctx *c)
{
  long i = c->hid0;
  T->perm--;
  if (T->level != 0 || T->nundo != c->hid0 + c->nhid) cs_fail ("an instance's reading left a scope open", 0);
  while (i < T->nundo) {
    struct cs_bind *b = T->undo[i++];
    long h = cs_hash (b->p, b->n);
    b->nxt = T->tab[h];
    T->tab[h] = b;
  }
  T->ctxbase = c->ctxbase; T->ndirs = c->ndirs;
  T->level = c->level; T->unnamed = c->unnamed; T->exdepth = c->exdepth; T->inenum = c->inenum; T->alone = c->alone;
  T->fnauto = c->fnauto; T->fnded = c->fnded; T->cexok = c->cexok; T->nsw = c->nsw; T->dconst = c->dconst;
  T->fn = c->fn; T->fnret = c->fnret; T->fnnode = c->fnnode; T->dqual = c->dqual; T->cur_specs = c->cur_specs;
  T->currec = c->currec; T->cls = c->cls; T->accls = c->accls;
  T->nsp = c->nsp; T->dns = c->dns; T->dforce = c->dforce;
  T->labels = c->labels; T->labcount = c->labcount;
}
/* ---- the templates ---- */
/* the struct, class or union of a template's declaration (decl / specs / struct / Box ...), or 0 */
static struct node *cx_tmpl_spec (struct node *decl)
{
  long i = 0;
  struct node *s;
  if (!cs_is (decl, "decl") || decl->count != 1 || !decl->kids[0]->count) return 0;
  s = decl->kids[0];
  while (i < s->count) {
    struct node *w = s->kids[i++];
    if (cs_is (w, "struct") || cs_is (w, "class") || cs_is (w, "union")) return w;
  }
  return 0;
}
/* a class template's parts: its name (a leaf), its { (0 for a declaration alone), 1 if it is a specialisation (<>) */
static struct node *cx_spec_parts (struct node *s, struct node **body, int *spz)
{
  struct node *tag = 0;
  long i = 0;
  *body = 0; *spz = 0;
  while (i < s->count) {
    struct node *w = s->kids[i++];
    if (cs_is (w, "{")) *body = w;
    else if (cs_is (w, "<>")) *spz = 1;
    else if (!w->count && !cs_is (w, "[[]]") && !tag) tag = w;
  }
  return tag;
}
static struct cx_tmpl *cx_tmpl_of (unsigned char *p, long n)
{
  struct cs_bind *b = cs_lookup_top (p, n, 4);
  return b ? b->v : 0;
}
static void cx_explicit_spec (struct cx_tmpl *tp, struct node *s, struct node *tag, struct node *body);
static void cx_def_note (struct node *n);
static void cx_inst_read (struct cx_tmpl *tp, struct cs_rec *r, struct node *s, struct node *own, int params);
/* a template of a namespace's scope (cs_external): a class template kept, its definition where it has one; a partial
   specialisation noted, an explicit one (template <>) made as the instance it is */
static void cx_tmpl_note (struct node *n)
{
  struct node *params, *s, *tag, *body, *ft;
  struct cx_tmpl *tp;
  int spz;
  if (!cs_is (n, "template") || n->count != 2 || T->currec || T->fn) return;
  params = n->kids[0];
  /* (an alias template: its type, read for each use with the arguments bound) */
  if (cs_is (n->kids[1], "using =") && n->kids[1]->count == 2 && !n->kids[1]->kids[0]->count) {
    struct node *nm = cs_ns_tag (n->kids[1]->kids[0]);
    if (cx_tmpl_of (nm->text, nm->len)) cs_fail ("an alias template declared twice", nm);
    tp = alloc (sizeof (struct cx_tmpl));
    tp->name = nm->text; tp->nlen = nm->len;
    tp->own = n->kids[1]->kids[0]->text; tp->olen = n->kids[1]->kids[0]->len;
    tp->params = params;
    tp->nsp = T->nsp; tp->unnamed = T->unnamed > 0;
    tp->alias = n->kids[1]->kids[1];
    cs_bind (tp->name, tp->nlen, 4, tp);
    return;
  }
  s = cx_tmpl_spec (n->kids[1]);
  if (!s) { cx_def_note (n); return; }
  tag = cx_spec_parts (s, &body, &spz);
  if (!tag) return;
  ft = cs_ns_tag (tag);
  tp = cx_tmpl_of (ft->text, ft->len);
  if (spz) {
    if (!tp) cs_fail ("a specialisation of a template not declared before", tag);
    if (params->count) { tp->partial = 1; return; }
    if (body) cx_explicit_spec (tp, s, tag, body);
    return;
  }
  if (!tp) {
    tp = alloc (sizeof (struct cx_tmpl));
    tp->name = ft->text; tp->nlen = ft->len;
    tp->own = tag->text; tp->olen = tag->len;
    tp->params = params;
    tp->nsp = T->nsp; tp->unnamed = T->unnamed > 0;
    tp->k = cs_is (s, "union") ? TY_UNION : TY_STRUCT;
    cs_bind (tp->name, tp->nlen, 4, tp);
  } else {
    /* (a parameter's default given by the declaration that has it) */
    long i = 0;
    if (params->count != tp->params->count) cs_fail ("a template declared again with other parameters", tag);
    while (i < params->count) {
      struct node *a = params->kids[i], *b = tp->params->kids[i];
      if (a->count && cs_is (a->kids[a->count - 1], "default") && !(b->count && cs_is (b->kids[b->count - 1], "default"))) tp->params = params;
      i++;
    }
  }
  if (body) {
    struct cs_rec *r;
    if (tp->spec) cs_fail ("a class template defined twice", tag);
    tp->spec = s;
    /* (an instance named before the template's definition, where no complete class was needed: read now) */
    for (r = tp->inst1; r; r = r->instnext)
      if (!r->complete) {
        struct cx_ctx ctxs;
        struct cs_buf b;
        long i = 0;
        cs_b_init (&b);
        cs_b_bytes (&b, r->tag, r->tlen);
        if (tp->nsp && tp->nsp->full) { b.p += tp->nsp->flen + 2; b.n -= tp->nsp->flen + 2; }
        cx_ctx_in (&ctxs, tp->nsp, tp->unnamed);
        cx_inst_read (tp, r, s, nd_text (b.p, b.n), 1);
        cx_ctx_out (&ctxs);
        (void) i;
      }
  }
}
/* ---- an instance's name ---- */
static void cx_tn_ty (struct cs_buf *b, struct cs_ty *t, struct node *where);
static void cx_tn_base (struct cs_buf *b, struct cs_ty *c, struct node *where)
{
  /* (the basic types by C++'s names, as g++ and gdb print them: ff's words would make two of them one, bool and
     unsigned char both u8; question 9 of m3-plan.md) */
  static char *bt[] = { "void", "bool", "char", "signed char", "unsigned char", "short", "unsigned short", "int", "unsigned int",
    "long", "unsigned long", "long long", "unsigned long long", "__int128", "unsigned __int128" };
  if (c->k >= TY_VOID && c->k <= TY_UINT128) { cs_b_str (b, bt[c->k]); return; }
  if (c->k == TY_FLOAT) { cs_b_str (b, "float"); return; }
  if (c->k == TY_DOUBLE) { cs_b_str (b, "double"); return; }
  if (c->k == TY_LDOUBLE) { cs_b_str (b, "long double"); return; }
  if ((c->k == TY_STRUCT || c->k == TY_UNION || c->k == TY_ENUM) && c->rec && c->rec->tag) {
    if (c->rec->infn || c->rec->unnamed) cs_notyet ("a template's argument that is a class of a function or of an unnamed namespace", where);
    /* (an instance whose name is cut by its full name: the name of one that holds it is cut by its own full name) */
    if (c->rec->lname) cs_b_bytes (b, c->rec->lname, c->rec->lnlen);
    else cs_b_bytes (b, c->rec->tag, c->rec->tlen);
    return;
  }
  cs_notyet ("a template's argument of this type", where);
}
static void cx_tn_ty (struct cs_buf *b, struct cs_ty *t, struct node *where)
{
  struct cs_ty *c = cs_canon (t);
  int q = c->q & (Q_CONST | Q_VOLATILE);
  if (c->k == TY_PTR) {
    cx_tn_ty (b, c->to, where);
    /* (built from pieces: a whole word's name in a C string would stop c2ff converting the page's words) */
    cs_b_str (b, c->ref == 1 ? " &" : c->ref == 2 ? " &&" : " *");
    cs_b_str (b, c->ref == 1 ? " reference" : c->ref == 2 ? " moved" : " pointer");
    if (q & Q_CONST) cs_b_str (b, " const");
    if (q & Q_VOLATILE) cs_b_str (b, " volatile");
    return;
  }
  if (c->k == TY_ARRAY || c->k == TY_FUNC) cs_notyet ("a template's argument of an array or function type", where);
  if (q & Q_CONST) cs_b_str (b, "const ");
  if (q & Q_VOLATILE) cs_b_str (b, "volatile ");
  cx_tn_base (b, cs_unqual (c), where);
}
static void cx_tn_arg (struct cs_buf *b, struct cx_targ *a, struct node *where)
{
  if (!a->isval) { cx_tn_ty (b, a->t, where); return; }
  if (cs_kind (a->t) == TY_BOOL) { cs_b_str (b, a->v ? "true" : "false"); return; }
  cs_b_ll (b, a->v);
}
/* ---- an instance ---- */
static int cx_targ_same (struct cx_targ *a, struct cx_targ *b)
{
  if (a->isval != b->isval) return 0;
  if (a->isval) return a->v == b->v;
  return cs_same_ty (a->t, b->t) && (cs_canon (a->t)->q & (Q_CONST | Q_VOLATILE)) == (cs_canon (b->t)->q & (Q_CONST | Q_VOLATILE));
}
/* a parameter's name and kind: 0 a type, 1 a value (its type in *vt), its default in *dfl */
static struct node *cx_param (struct node *p, int *val, struct node **dfl)
{
  struct node *nm = 0;
  long i = 0;
  *dfl = 0; *val = 0;
  if (cs_is (p, "template param")) cs_notyet ("a template's template parameter (M3's step 5)", p);
  if (cs_is (p, "param")) *val = 1;
  else if (!cs_is (p, "typename") && !cs_is (p, "class")) cs_notyet ("a template's parameter of this kind", p);
  while (i < p->count) {
    struct node *w = p->kids[i++];
    if (cs_is (w, "default")) *dfl = w->kids[0];
    else if (cs_is (w, "...")) cs_notyet ("a variadic template (M3's step 5)", p);
    else if (!w->count && !nm && !(*val && i == 1)) nm = w;
  }
  return nm;
}
/* an argument as the parameter p takes it, the node a (a type or a constant) */
/* 1 if the tree a names C++'s wchar_t, char16_t, char32_t or char8_t (csema's are C's types yet, so Box<wchar_t> would be
   Box<int>) */
static int cx_wide_in (struct node *a)
{
  long i = 0;
  if (!a->count && (cs_is (a, "wchar_t") || cs_is (a, "char16_t") || cs_is (a, "char32_t") || cs_is (a, "char8_t"))) return 1;
  while (i < a->count) if (cx_wide_in (a->kids[i++])) return 1;
  return 0;
}
static void cx_arg_of (struct cx_targ *g, struct node *p, int val, struct node *a)
{
  if (!val) {
    if (!cs_is (a, "type")) cs_notyet ("a template's argument that is no type where a type is its parameter", a);
    if (cx_wide_in (a)) cs_notyet ("wchar_t, char16_t, char32_t or char8_t in a template's argument (not types of their own yet)", a);
    g->t = cs_type_of_name (a);
    g->isval = 0;
    return;
  }
  {
    struct cs_spec spc;
    struct cs_ex *e;
    long long v = 0;
    struct cs_ty *pt = cs_type_of_specs (p->kids[0], &spc);
    if (cs_is (a, "type")) cs_fail ("a type where a template's parameter is a value", a);
    e = cs_rv (cs_ex_of (a));
    T->cexok++;
    if (!cs_is_int (e->t) || !cs_eval (e, &v)) cs_notyet ("a template's argument that is no integer constant", a);
    T->cexok--;
    g->t = pt;
    g->v = cs_wrap (v, pt);
    g->isval = 1;
  }
}
/* bind the parameters 0 .. k - 1 to their arguments: by their own names (at a scope of their own, where a default
   is read), or (r) as the instance's member types and constants (Box<int>::T) */
static void cx_bind_params (struct cx_tmpl *tp, struct cx_targ *g, long k, struct cs_rec *r)
{
  long i = 0;
  while (i < k) {
    int val;
    struct node *dfl, *nm = cx_param (tp->params->kids[i], &val, &dfl);
    if (nm) {
      struct cs_decl *d = alloc (sizeof (struct cs_decl));
      long l;
      d->k = val ? DK_ENUMC : DK_TYPEDEF;
      d->t = g[i].t;
      d->val = g[i].v;
      d->tparm = 1;
      if (r) { d->name = cs_clscat (r, nm->text, nm->len, &l); d->nlen = l; d->cls = r; }
      else { d->name = nm->text; d->nlen = nm->len; }
      cs_bind (d->name, d->nlen, 0, d);
    }
    i++;
  }
  if (r) r->hasnest = 1;
}
/* the template named by nm (a leaf, or ns::Box), where it is used */
static struct cx_tmpl *cx_tmpl_named (struct node *nm)
{
  struct cs_bind *b = cs_is (nm, "::") ? cs_qlook_b (nm, 4) : cs_nlook_b (nm->text, nm->len, 4);
  if (!b) { cs_tname_stop (cs_is (nm, "::") ? nm->kids[nm->count - 1] : nm); cs_fail ("an unknown template", nm); }
  return b->v;
}
/* the instance a use names: w is <> (the template's name first, then its arguments) or ns::Box<...> (:: whose last is
   the <>) */
static struct cs_ty *cx_inst_make (struct cx_tmpl *tp, struct node *a);
static struct cs_ty *cx_inst_of (struct node *w)
{
  struct node *a = w, *nm;
  if (cs_is (w, "::")) {
    long j = 0;
    a = w->kids[w->count - 1];
    nm = nd ("::");
    while (j < w->count - 1) { if (cs_is (w->kids[j], "<>")) cs_notyet ("a class template's member class (Box<int>::Part)", w); nd_add (nm, w->kids[j]); j++; }
    nd_add (nm, a->kids[0]);
  } else nm = a->kids[0];
  if (nm->count && !cs_is (nm, "::")) cs_notyet ("a template's name of this form", a);
  return cx_inst_make (cx_tmpl_named (nm), a);
}
/* (cs_qual_split) the class a qualified name's part a (Box<int>) names, the template looked up in the namespace x (0:
   where it is used) */
static struct cs_rec *cx_inst_rec (struct node *a, struct cs_nsp *x)
{
  struct cx_tmpl *tp;
  if (a->kids[0]->count) cs_notyet ("a template's name of this form", a);
  if (x) { struct cs_bind *b = cs_lookup_in (x, a->kids[0]->text, a->kids[0]->len, 4); if (!b) cs_fail ("an unknown template", a->kids[0]); tp = b->v; }
  else tp = cx_tmpl_named (a->kids[0]);
  return cx_inst_make (tp, a)->rec;
}
static void cx_defs_apply (struct cx_tmpl *tp, struct cs_rec *r, long from);
/* the instance of tp the use a names (<>: the template's name, then its arguments) */
static struct cs_ty *cx_inst_make (struct cx_tmpl *tp, struct node *a)
{
  struct cx_targ *g;
  struct cs_buf b;
  struct cx_ctx ctxs;
  struct cs_rec *r;
  struct cs_bind *x;
  long np, na, i, keep;
  np = tp->params->count;
  na = a->count - 1;
  /* (a parameter of a kind not made yet stops before the arguments are counted: a pack, a template's) */
  i = 0;
  while (i < np) { int val; struct node *dfl; cx_param (tp->params->kids[i], &val, &dfl); i++; }
  if (na > np) cs_fail ("more arguments than the template has parameters", a);
  g = alloc ((np + 1) * sizeof (struct cx_targ));
  /* (the arguments where they are written) */
  i = 0;
  while (i < na) {
    int val;
    struct node *dfl, *p = tp->params->kids[i];
    cx_param (p, &val, &dfl);
    cx_arg_of (&g[i], p, val, a->kids[i + 1]);
    i++;
  }
  /* (the defaults where the template stands, the parameters before each bound; the trailing arguments equal to their
     defaults left out of the name, the user's 2 (c)) */
  cx_ctx_in (&ctxs, tp->nsp, tp->unnamed);
  i = na;
  while (i < np) {
    int val;
    struct node *dfl, *p = tp->params->kids[i];
    long m = cs_scope_in ();
    cx_param (p, &val, &dfl);
    if (!dfl) cs_fail ("fewer arguments than the template has parameters without defaults", a);
    cx_bind_params (tp, g, i, 0);
    cx_arg_of (&g[i], p, val, dfl);
    cs_scope_out (m);
    i++;
  }
  keep = np;
  while (keep > 0) {
    int val;
    struct node *dfl, *p = tp->params->kids[keep - 1];
    struct cx_targ dv;
    cx_param (p, &val, &dfl);
    if (!dfl) break;
    if (keep - 1 < na) {
      long m = cs_scope_in ();
      cx_bind_params (tp, g, keep - 1, 0);
      cx_arg_of (&dv, p, val, dfl);
      cs_scope_out (m);
      if (!cx_targ_same (&dv, &g[keep - 1])) break;
    }
    keep--;
  }
  /* (an alias template's use is its type) */
  if (tp->alias) {
    long m = cs_scope_in ();
    struct cs_ty *t;
    cx_bind_params (tp, g, np, 0);
    t = cs_type_of_name (tp->alias);
    cs_scope_out (m);
    cx_ctx_out (&ctxs);
    return t;
  }
  cs_b_init (&b);
  cs_b_bytes (&b, tp->own, tp->olen);
  cs_b_byte (&b, '<');
  i = 0;
  while (i < keep) { if (i) cs_b_str (&b, ", "); cx_tn_arg (&b, &g[i], a); i++; }
  cs_b_byte (&b, '>');
  {
    long l;
    unsigned char *full = cs_nscat (tp->nsp, b.p, b.n, &l), *lname = 0;
    long lnlen = 0;
    /* (a name over 200 bytes, the user's 5 (a): cut after the last ", " that fits, then ...# and the 16 hex digits of
       FNV-1a 64 of the full name, which goes in a comment) */
    if (l > 200) {
      unsigned long long h = 14695981039346656037ULL;
      long pre = l - b.n, c = -1, j = 0;
      static char hx[] = "0123456789abcdef";
      struct cs_buf u;
      while (j < l) { h = (h ^ full[j]) * 1099511628211ULL; j++; }
      j = 0;
      while (j + 1 < b.n && pre + j + 2 + 4 + 16 <= 200) { if (b.p[j] == ',' && b.p[j + 1] == ' ') c = j + 2; j++; }
      if (c < 0) cs_notyet ("a template's instance whose name over 200 bytes has no \", \" early enough to cut it at", a);
      lname = full; lnlen = l;
      cs_b_init (&u);
      cs_b_bytes (&u, b.p, c);
      cs_b_str (&u, "...#");
      j = 60;
      while (j >= 0) { cs_b_byte (&u, hx[(h >> j) & 15]); j -= 4; }
      b = u;
      full = cs_nscat (tp->nsp, b.p, b.n, &l);
    }
    x = cs_lookup_top (full, l, 1);
    if (x) {
      struct cs_rec *o = x->v;
      /* (two full names that give one cut name, the user's 5 (a): a stop) */
      if (lname && !(o->lname && cs_eqb (o->lname, o->lnlen, lname, lnlen))) cs_fail ("two template instances whose full names give one cut name", a);
      cx_ctx_out (&ctxs);
      return cs_rec_ty (o);
    }
    if (tp->partial) cs_notyet ("an instance of a template that has partial specialisations (M3's step 5)", a);
    r = cs_new_rec (tp->k, nd_text (full, l), a);
    r->tmpl = tp;
    r->targs = g;
    r->ntargs = np;
    r->isinst = 1;
    r->lname = lname;
    r->lnlen = lnlen;
    r->instnext = tp->inst1;
    tp->inst1 = r;
    cs_bind (full, l, 1, r);
    if (tp->spec) cx_inst_read (tp, r, tp->spec, nd_text (b.p, b.n), !tp->explicit);
    if (tp->spec && !tp->explicit) cx_defs_apply (tp, r, 0);
  }
  cx_ctx_out (&ctxs);
  return cs_rec_ty (r);
}
/* the instance r's body: the template's definition s read as the class r (own: its name, its namespace's left out),
   its parameters its member types and constants (not an explicit specialisation's), its own name (Box, the injected
   class name) r */
static void cx_inst_read (struct cx_tmpl *tp, struct cs_rec *r, struct node *s, struct node *own, int params)
{
  struct cs_spec *spc = alloc (sizeof (struct cs_spec));
  long l;
  unsigned char *inj = cs_clscat (r, tp->own, tp->olen, &l);
  struct node *stag = T->inst_tag, *sspec = T->inst_spec;
  if (params) cx_bind_params (tp, r->targs, r->ntargs, r);
  cs_bind (inj, l, 1, r);
  r->hasnest = 1;
  T->inst_tag = own;
  T->inst_spec = s;
  cs_rec_spec (s, spc, 0);
  T->inst_tag = stag;
  T->inst_spec = sspec;
}
/* template <> struct Box<bool> { ... }: the instance Box<bool> is this class */
static void cx_explicit_spec (struct cx_tmpl *tp, struct node *s, struct node *tag, struct node *body)
{
  struct node *a = 0, *w;
  long i = 0;
  (void) tag; (void) body;
  while (i < s->count) { if (cs_is (s->kids[i], "<>")) a = s->kids[i]; i++; }
  /* (cparse's <> of a specialisation has its arguments alone: the template's name put first, as a use has it) */
  w = nd ("<>");
  nd_add (w, nd_text (tp->own, tp->olen));
  i = 0;
  while (i < a->count) { nd_add (w, a->kids[i]); i++; }
  {
    /* (made as an instance whose definition is this one) */
    struct cx_tmpl one = *tp;
    struct cs_bind *b = cs_lookup_top (tp->name, tp->nlen, 4);
    one.spec = s;
    one.partial = 0;
    one.explicit = 1;
    b->v = &one;
    {
      struct cs_ty *t = cx_inst_of (w);
      b->v = tp;
      if (t->rec) t->rec->tmpl = tp;
    }
  }
}
/* ---- a class template's members defined outside it ---- */
/* the qualified name of what a definition n of a namespace's scope defines (a function's, a constructor's, a static
   data member's: cparse's ::), or 0 */
static struct node *cx_def_qual (struct node *n)
{
  struct node *q = 0;
  if (cs_is (n, "ctor") || cs_is (n, "ctor explicit") || cs_is (n, "ctor constexpr") || cs_is (n, "ctor explicit constexpr") || cs_is (n, "dtor")) q = n->kids[0];
  else if (cs_is (n, "fun def") && n->count > 1) q = n->kids[1];
  else if (cs_is (n, "decl") && n->count == 2 && n->kids[1]->count) q = n->kids[1]->kids[0];
  while (q && q->count && !cs_is (q, "::")) q = q->kids[0];
  return q && cs_is (q, "::") ? q : 0;
}
/* the template whose instance the qualified name q's parts name (Box<U>::get, ns::Box<U>::get), its <> in *a; 0 if none */
static struct cx_tmpl *cx_def_tmpl (struct node *q, struct node **a)
{
  long j = 0;
  struct node *nm;
  struct cs_bind *b;
  while (j < q->count - 1 && !cs_is (q->kids[j], "<>")) j++;
  if (j == q->count - 1) return 0;
  *a = q->kids[j];
  if (!j) nm = (*a)->kids[0];
  else { long i = 0; nm = nd ("::"); while (i < j) nd_add (nm, q->kids[i++]); nd_add (nm, (*a)->kids[0]); }
  b = cs_is (nm, "::") ? cs_qlook_b (nm, 4) : cs_nlook_b (nm->text, nm->len, 4);
  return b ? b->v : 0;
}
static void cx_def_one (struct cx_tmpl *tp, struct cs_rec *r, struct node *n);
/* template <typename U> U Box<U>::get () const { ... }: kept with its template, read for each instance (those made
   already now, the others when they are made) */
static void cx_def_note (struct node *n)
{
  struct node *q = cx_def_qual (n->kids[1]), *a;
  struct cx_tmpl *tp = q ? cx_def_tmpl (q, &a) : 0;
  struct cs_rec *r;
  if (!tp) return;
  if (tp->ndefs == tp->roomdefs) {
    long m = tp->roomdefs * 2 + 8, i = 0;
    struct node **v = alloc (m * sizeof (struct node *));
    while (i < tp->ndefs) { v[i] = tp->defs[i]; i++; }
    tp->defs = v;
    tp->roomdefs = m;
  }
  tp->defs[tp->ndefs++] = n;
  for (r = tp->inst1; r; r = r->instnext) if (r->complete) cx_def_one (tp, r, n);
}
static void cx_defs_apply (struct cx_tmpl *tp, struct cs_rec *r, long from)
{
  while (from < tp->ndefs) cx_def_one (tp, r, tp->defs[from++]);
}
/* the definition n (template / params / the definition) read for the instance r: its own parameters' names bound to
   r's arguments (at a scope of their own, where it is read; a method's kept with it, for its body made later) */
static void cx_def_one (struct cx_tmpl *tp, struct cs_rec *r, struct node *n)
{
  struct cx_ctx ctxs;
  struct cx_tmpl own = *tp;
  long m;
  if (n->kids[0]->count != tp->params->count) cs_notyet ("a member defined outside its class template with other parameters (a member template)", n);
  own.params = n->kids[0];
  cx_ctx_in (&ctxs, tp->nsp, tp->unnamed);
  m = cs_scope_in ();
  cx_bind_params (&own, r->targs, r->ntargs, 0);
  T->inst_defp = n->kids[0];
  T->inst_defr = r;
  cs_external (n->kids[1]);
  T->inst_defp = 0;
  T->inst_defr = 0;
  cs_scope_out (m);
  cx_ctx_out (&ctxs);
}
/* ---- an instance's methods, made where they are used ---- */
static int cx_lazy (struct cs_decl *d) { return d->cls && d->cls->isinst && d->mkind == 1 && !d->mvirt && d->mdef && !d->body; }
static long cx_made;
static void cx_use_st (struct cs_st *s);
static void cx_use_ex (struct cs_ex *e)
{
  long i = 0;
  if (!e) return;
  if (e->d && e->d->k == DK_FUNC && cx_lazy (e->d)) {
    struct cx_ctx ctxs;
    struct cs_decl *d = e->d;
    cx_ctx_in (&ctxs, d->cls->nsp, d->cls->unnamed);
    if (d->mtparams) {
      struct cx_tmpl own = *d->cls->tmpl;
      long m = cs_scope_in ();
      own.params = d->mtparams;
      cx_bind_params (&own, d->cls->targs, d->cls->ntargs, 0);
      cx_method_body (d);
      cs_scope_out (m);
    } else cx_method_body (d);
    cx_ctx_out (&ctxs);
    cx_made++;
  }
  while (i < e->nk) { cx_use_ex (e->kid[i]); i++; }
  if (e->st) cx_use_st (e->st);
}
static void cx_use_decl (struct cs_decl *d)
{
  long i = 0;
  if (!d) return;
  if (d->init) cx_use_ex (d->init);
  while (i < d->ncargs) { cx_use_ex (d->cargs[i]); i++; }
}
static void cx_use_st (struct cs_st *s)
{
  long i = 0;
  struct cs_dl *l;
  if (!s) return;
  cx_use_ex (s->e); cx_use_ex (s->e2); cx_use_ex (s->e3);
  cx_use_st (s->a); cx_use_st (s->b);
  while (i < s->nk) { cx_use_st (s->kid[i]); i++; }
  i = 0;
  while (i < s->nops) { cx_use_ex (s->ops[i]); i++; }
  for (l = s->dl; l; l = l->nxt) cx_use_decl (l->d);
}
/* (the unit's end: each method of an instance that a function reaches made, until none is new) */
static void cx_inst_finish (void)
{
  do {
    struct cs_top *t;
    struct cs_rec *r;
    cx_made = 0;
    for (t = T->top1; t; t = t->nxt) if (t->d) { cx_use_st (t->d->body); cx_use_decl (t->d); }
    for (t = T->ext1; t; t = t->nxt) if (t->d) { cx_use_st (t->d->body); cx_use_decl (t->d); }
    for (r = T->allrec1; r; r = r->allnext) {
      long i = 0;
      while (i < r->nmeth) { cx_use_st (r->meth[i]->body); i++; }
      i = 0;
      while (i < r->nsdat) { cx_use_decl (r->sdat[i]); i++; }
    }
  } while (cx_made);
}
