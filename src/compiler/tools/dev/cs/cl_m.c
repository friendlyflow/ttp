/* Copyright (C) 2026 Nico Verrijdt
   This file is part of ttp. It is free software: you can redistribute it
   and/or modify it under the terms of the GNU General Public License as
   published by the Free Software Foundation, version 3 of the License.
   It comes with no warranty. See the file LICENSE for the full text.  */

/* cl_m.c (in cs.c): what a unit's roots reach, its types, the page: gen/c2ff.pl's main */
static void cl_read_index (void);
/* into a unit: what is its own, and T and the parser's marks; 0: none (T stays) */
static void cl_enter (struct cl_unit *u)
{
  struct cl_unit *o = C->cu;
  if (o == u) return;
  if (o) {
    o->own = C->own; o->constint = C->constint; o->ownfn = C->ownfn; o->text_item = C->text_item;
    o->owntd = C->owntd; o->ownrec = C->ownrec; o->ownanon = C->ownanon;
  }
  if (u) {
    C->own = u->own; C->constint = u->constint; C->ownfn = u->ownfn; C->text_item = u->text_item;
    C->owntd = u->owntd; C->ownrec = u->ownrec; C->ownanon = u->ownanon;
    C->ifile = u->i;
    T = u->t;
    c_state_set (u->s);
  } else {
    C->own = C->empty; C->constint = C->empty; C->ownfn = C->empty; C->text_item = C->empty;
    C->owntd = C->empty; C->ownrec = C->empty; C->ownanon = C->empty;
  }
  C->cu = u;
}
static void cl_ifunc_node (char *name, struct cs_decl *d)
{
  struct cs_ty *f;
  /* (an asm-form ifunc, cl_asm_ifuncs: its type a declaration's of its name, as its callers have it (elf's
     ifuncmain1.c: extern int foo (void)); with none, its resolver's) */
  if (cl_val (&C->ifasm_def, name)) { struct cs_decl *o = cl_get (&C->ifdecl, name); if (o) d->t = o->t; }
  f = cs_canon (d->t);
  struct cl_list *x = cl_l ();
  long i = 0;
  cl_enter (0);
  cl_w (x, "ifunc");
  cl_w (x, cl_ffname (d->sp->ifunc));
  cl_ctype (f->to, x);
  while (i < f->np) {
    cl_push (x, cl_nl (cl_cat3 ("p", cl_num (i + 1), ":"), cl_ct (f->ps[i])));
    i++;
  }
  cl_out_of (cl_nl (cl_cat (cl_ffname (name), ":"), x), d->unit);
  cl_want (d->sp->ifunc);
}
static void cl_want_ctors (void)
{
  long i = 0;
  struct cl_list *l = &C->cu->ctors;
  while (i < l->n) { cl_want ((char *) l->v[i]->text); i++; }
}
static char *cl_next_name (void)
{
  if (C->attodo < C->ntodo) {
    char *s = (char *) C->todo[C->attodo];
    C->attodo = C->attodo + 1;
    return s;
  }
  while (C->atroots < C->nroots) {
    char *r = C->roots[C->atroots];
    C->atroots = C->atroots + 1;
    if (!cl_val (&C->done, r)) { cl_set (&C->done, r); return r; }
  }
  return 0;
}
/* (a definition left out: what it had made stays; the state of the one being translated goes) */
static void cl_leave_out (char *name)
{
  C->jb = 0;
  C->cur_fn = 0;
  C->cur_global = 0;
  C->has_cur_global = 0;
  C->in_global = 0;
  C->lfile = 0;
  C->lline = 0;
  cl_set (&C->left_out, cl_ffname (name));
  err_str ("csema: left out: ");
  err_str (name);
  err_str ("\n");
}
/* what a unit's definitions have under with: its top-level asm's absolute
   symbols (glibc's _NL_CURRENT_DEFINE flags), its globals of the used
   attribute (stdio.c's _IO_file_doallocate_p, which keeps filedoalloc.o in
   a static link) and what it defines that some unit references weakly
   (malloc.c's __ptmalloc_init, which libc_early_init.c calls only if
   linked), and what its top-level asm makes .globl that another unit defines
   (an undefined reference of its object): placing any of its definitions
   places these too, as ld's object member brings all its symbols */
static struct cl_list *cl_unit_with (struct cl_unit *u)
{
  long i = 0;
  if (u->wdone) return &u->wwith;
  u->wdone = 1;
  while (i < u->absnames.n) { cl_push (&u->wwith, u->absnames.v[i]); i++; }
  i = 0;
  while (i < u->used.n) { cl_push (&u->wwith, u->used.v[i]); i++; }
  /* (a name its top-level asm makes .globl that another unit defines: ld's undefined reference, which pulls that
     member in; pthread_cancel.c's .globl ___pthread_unwind_next brings unwind.o, so __pthread_unwind, which
     __do_cancel references weakly: else the cancelled thread called 0, tst-setvbuf2) */
  i = 0;
  while (i < u->asmglobl.n) {
    char *nm = (char *) u->asmglobl.v[i]->text;
    struct cs_decl *d = cl_get (&C->fn, nm);
    struct cl_unit *du = 0;
    int known = 1;
    if (!d) d = cl_get (&C->var, nm);
    if (d) du = d->unit;
    else if (cl_get (&C->alias, nm)) du = cl_get (&C->aliasunit, nm);
    else known = 0;
    if (known && du != u && !cl_get (&C->absdef, nm)) cl_push (&u->wwith, u->asmglobl.v[i]);
    i++;
  }
  i = 0;
  while (i < C->wrl.n) {
    char *nm = (char *) C->wrl.v[i]->text;
    struct cs_decl *d = cl_get (&C->fn, nm);
    struct cl_unit *du = 0;
    if (!d) d = cl_get (&C->var, nm);
    if (d) du = d->unit;
    else if (cl_get (&C->alias, nm)) du = cl_get (&C->aliasunit, nm);
    else if (cl_get (&C->absdef, nm)) du = cl_get (&C->absdef, cl_cat (nm, " unit"));
    if (du == u && !cl_get (&C->absdef, nm)) cl_push (&u->wwith, C->wrl.v[i]);
    i++;
  }
  return &u->wwith;
}
/* with / names first under a definition x of the unit u (cl_unit_with), but
   the names it is itself */
static void cl_with_first (struct node *x, struct cl_unit *u, char *self)
{
  struct node *w;
  struct cl_list *l;
  long i = 0, j;
  if (!u || !x) return;
  l = cl_unit_with (u);
  w = cl_n ("with");
  while (i < l->n) {
    char *nm = (char *) l->v[i]->text;
    if (!cl_eq (nm, self)) { nd_add (w, cl_n (cl_ffname (nm))); cl_want (nm); }
    i++;
  }
  l = self ? cl_get (&C->withfn, self) : 0;
  i = 0;
  while (l && i < l->n) { char *nm = (char *) l->v[i]->text; nd_add (w, cl_n (cl_ffname (nm))); cl_want (nm); i++; }
  if (!w->count) return;
  nd_add (x, w);
  /* (F-34 (A), L1: after a C static's mark, which stays first under the name) */
  j = x->count > 2 && cl_leaf (x->kids[0]) && cl_is (x->kids[0], "static") ? 1 : 0;
  i = x->count - 1;
  while (i > j) { x->kids[i] = x->kids[i - 1]; i--; }
  x->kids[j] = w;
}
/* (C++'s RTTI, Q23: each dynamic class the tree has that gets a type_info, a constructor reaching it or not, its
   vtable's functions (cl_want_vt), until no more: a class only typeid or dynamic cast names is dynamic in the tree as
   g++ has it, its type_info's words g++'s (__vmi for one whose base is not at 0), where its virtual functions are
   all defined (cl_vt_defined); without RTTI nothing new) */
static void cl_reach (void);
/* 1 if every virtual function of the class c and its bases that its vtable calls has a definition in a unit (else
   the class is written as a constructor leaves it: libstdc++'s std::bad_cast, its destructor in no unit) */
static int cl_vt_defined (struct cs_rec *c)
{
  struct cs_rec *stk[64], *r;
  int ns = 0;
  stk[ns++] = c;
  while (ns) {
    long j = 0;
    int bk = 0;
    r = stk[--ns];
    while (j < r->nmeth) {
      struct cs_decl *m = r->meth[j++];
      if (m->mvirt && m->mkey && !m->mdel && !(m->mpure && !m->mdef) && !cl_get (&C->fn, m->mkey)) return 0;
    }
    while (bk < r->nbase && ns < 64) stk[ns++] = r->bases[bk++];
  }
  return 1;
}
static void cl_want_vts (void)
{
  while (cs_rtti_used) {
    long nt, k = 0, before = C->ntodo;
    char **keys = cl_keys (&C->wanttag, &nt);
    while (k < nt) {
      struct cs_rec *r = cl_get (&C->rec, keys[k]);
      if (r && r->dyn && r->tiwant && cl_vt_defined (r)) cl_want_vt (r);
      k++;
    }
    if (C->ntodo == before) return;
    cl_reach ();
  }
}
static void cl_reach (void)
{
  char *name;
  long buf[64];
  while ((name = cl_next_name ())) {
    char *a = cl_get (&C->alias, name);
    struct cs_decl *d;
    if (a) {
      struct cl_list *x = cl_l ();
      /* (of what its unit names: a static of its own) */
      cl_enter (cl_get (&C->aliasunit, name));
      a = cl_own (a);
      cl_w (x, "alias");
      cl_w (x, cl_ffname (a));
      cl_out_of (cl_nl (cl_cat (cl_ffname (name), ":"), x), cl_get (&C->aliasunit, name));
      cl_want (a);
      continue;
    }
    d = cl_get (&C->ifunc, name);
    if (d) { cl_ifunc_node (name, d); continue; }
    d = cl_get (&C->fn, name);
    if (d) {
      struct node *f;
      cl_enter (d->unit);
      cl_want_ctors ();
      if (C->keep_going) {
        if (((long (*)(long *)) cp_jump[0]) (buf)) { cl_leave_out (name); continue; }
        C->jb = buf;
      }
      f = cl_function (name, d);
      C->jb = 0;
      /* (C++: a method goes under its struct, cl_record_node; a static method's class is written though nothing else
         names it, a class of static methods alone: Audit::total, Q13) */
      if (d->cls) { d->mnode = f; if (d->mstatic) cl_ct (cs_rec_ty (d->cls)); continue; }
      cl_with_first (f, d->unit, name);
      cl_out (f);
      continue;
    }
    d = cl_get (&C->var, name);
    if (d) {
      struct node *v;
      char *nn = 0;
      cl_enter (d->unit);
      cl_want_ctors ();
      if (C->keep_going) {
        if (((long (*)(long *)) cp_jump[0]) (buf)) { cl_leave_out (name); continue; }
        C->jb = buf;
      }
      C->cur_global = name;
      C->has_cur_global = 1;
      if (!cl_eq (name, cl_dn (d))) nn = cl_ffname (name);
      if (d->cls && d->mstatic) nn = cl_sown (d);
      v = cl_decl (d, 1, nn);
      C->has_cur_global = 0;
      C->jb = 0;
      /* (C++, Q13: a static data member goes under its struct, static first, cl_record_node) */
      if (d->cls && d->mstatic) {
        struct cl_list *x = cl_l ();
        long q = 0;
        /* (Q15 (b): private or protected first) */
        if (d->macc) cl_push (x, cl_n (d->macc == 1 ? "protected" : "private"));
        cl_push (x, cl_n ("static"));
        while (q < v->count) { cl_push (x, v->kids[q]); q++; }
        d->mnode = cl_nl (cl_txt (v), x);
        cl_ct (cs_rec_ty (d->cls));
        continue;
      }
      cl_with_first (v, d->unit, name);
      cl_out (v);
      continue;
    }
    /* a data alias at an offset of a unit's top-level asm (cl_asm_absdefs): alias / T / K, T wanted */
    if (cl_get (&C->asmoff, name)) {
      struct cl_list *x = cl_l ();
      struct node *t = cl_get (&C->asmoff, name);
      cl_enter ((struct cl_unit *) cl_get (&C->asmoff, cl_cat (name, " unit")));
      cl_w (x, "alias");
      cl_w (x, cl_ffname (cl_own (cl_txt (t))));
      cl_push (x, cl_n (cl_txt (t->kids[0])));
      cl_out (cl_nl (cl_cat (cl_ffname (name), ":"), x));
      cl_want (cl_own (cl_txt (t)));
      continue;
    }
    /* an absolute symbol of a unit's top-level asm (cl_asm_absdefs): a char of its value there */
    if (cl_get (&C->absdef, name)) {
      struct cl_list *x = cl_l ();
      struct node *vn = cl_get (&C->absdef, name);
      cl_enter ((struct cl_unit *) cl_get (&C->absdef, cl_cat (name, " unit")));
      cl_w (x, "char");
      cl_push (x, cl_n ((char *) vn->text));
      cl_out (cl_nl (cl_cat (cl_ffname (name), ":"), x));
      continue;
    }
    cl_enter (0);
    d = cl_get (&C->weak, name);
    if (d && cl_val (&C->treedefs, cl_ffname (name))) continue;
    if (d) {
      struct cl_list *x = cl_l ();
      struct node *w;
      cl_w (x, "weak");
      if (d->k == DK_FUNC) { cl_w (x, "function"); cl_ctype (cs_canon (d->t)->to, x); }
      else cl_ctype (d->t, x);
      w = cl_nl (cl_cat (cl_ffname (name), ":"), x);
      cl_out_of (w, 0);
      continue;
    }
    /* a section's bounds: the section's globals come with them */
    if (cl_starts (name, "__start_") || cl_starts (name, "__stop_")) {
      char *sec = name + (cl_starts (name, "__start_") ? 8 : 7);
      struct cl_list *l = cl_get (&C->section, sec);
      if (l) { long i = 0; while (i < l->n) { cl_want ((char *) l->v[i]->text); i++; } continue; }
    }
    /* (C++: a method that is declared and reached and that no unit defines: C++'s undefined reference at link time;
       left out, its class would lose it, a virtual one its slot; a deleted one and a pure one without a body have none) */
    d = cl_get (&C->mwant, name);
    if (d && d->cls && !d->mdel && !(d->mpure && !d->mdef))
      cs_fail (cl_cat3 (cl_copy (d->cls->tag, d->cls->tlen), "::", cl_cat (cl_mbase (d), " is declared, reached, and defined in no unit")), 0);
    /* no definition: left out, as c2ff says */
  }
}
static char *cl_unit_name_of (struct cl_unit *u)
{
  /* s{^.*\/([^/]+/[^/]+)\.i$}{$1} */
  char *s;
  long n, e, slashes = 0, b;
  if (!u) return "weak";
  s = u->i;
  n = cstrlen (s);
  e = n;
  if (cl_ends (s, ".i")) e = n - 2;
  b = e;
  while (b > 0) { if (s[b - 1] == '/') { slashes++; if (slashes == 2) break; } b--; }
  /* (not of that form: as it is) */
  if (slashes < 2 || !cl_ends (s, ".i")) return s;
  return cl_copy ((unsigned char *) s + b, e - b);
}
static char *cl_unit_name (void) { return cl_unit_name_of (C->cu); }
static void cl_enum_rename (char *c, char **out)
{
  char *n = cl_ffname (c);
  struct cl_list *refs = cl_get (&C->enumref, c);
  *out = n;
  if (!cl_val (&C->enumused, n) || !refs || !cl_get (&C->enumunit, c)) return;
  {
    char *nw = cl_ffname (cl_cat3 (c, " ", cl_unit_name_of (cl_get (&C->enumunit, c))));
    long i = 0;
    while (i < refs->n) { refs->v[i]->text = (unsigned char *) nw; refs->v[i]->len = cstrlen (nw); i++; }
    *out = nw;
  }
}
/* (C++: a member = delete, Q8's 3: under its name the mark delete, its explicit and const, its type run, its
   parameters, no body) */
static struct node *cl_deleted (struct cs_decl *d)
{
  struct cl_list *ps = cl_l ();
  struct cs_ty *f = cs_canon (d->t);
  long i = 0;
  if (d->mvirt) cl_push (ps, cl_n ("virtual"));
  if (d->mpure) cl_push (ps, cl_n ("pure"));
  if (d->macc) cl_push (ps, cl_n (d->macc == 1 ? "protected" : "private"));
  if (d->mdel) cl_push (ps, cl_n ("delete"));
  if (d->mexpl) cl_push (ps, cl_n ("explicit"));
  if (d->mconst) cl_push (ps, cl_n ("const"));
  if (d->mkind < 2) cl_append (ps, cl_ct (f->to));
  while (i < d->np) {
    char *pn;
    if (d->ps[i].name && d->ps[i].nlen) pn = cl_copy (d->ps[i].name, d->ps[i].nlen);
    else pn = cl_cat ("p", cl_num (i + 1));
    cl_push (ps, cl_nl (cl_cat (cl_lname (pn), ":"), cl_ct (d->ps[i].t)));
    i++;
  }
  if (f->var) cl_push (ps, cl_n ("..."));
  return cl_nl (cl_cat (cl_vmeth (d), ":"), ps);
}
/* (C++, Q13: r's static data members that something reached, among its fields: those of place at (and after it, last)) */
static void cl_statics_at (struct cl_list *x, struct cs_rec *r, long at, int last)
{
  long k = 0;
  while (r && k < r->nsdat) {
    struct cs_decl *s = r->sdat[k], *v;
    if (s->mfpos == at || (last && s->mfpos > at)) {
      v = cl_get (&C->var, cl_own (cl_dn (s)));
      if (v && v->mnode) cl_push (x, v->mnode);
    }
    k++;
  }
}
/* (C++, Q16: the nested types of r that go before its field at (last: at or after it): their place, the count of x's
   children now) */
static void cl_nest_at (struct cl_list *x, struct cs_rec *r, long at, int last)
{
  long k = 0;
  while (r && r->hasnest && k < C->nnest) {
    struct cs_rec *n = C->nest[k];
    if (n->outer == r && (n->nestat == at || (last && n->nestat > at))) n->nestat = 0 - 1 - x->n;
    k++;
  }
}
/* (Q23, the user's (a) of 2027-01-01 10:14) the Itanium name of the class r, as g++'s type_info holds it (_ZTS without
   _ZTS; name () is it without a leading *): its namespaces (std as St), an unnamed one's _GLOBAL__N_1, the classes it is
   nested in, then its own name, each as its length and text, N ... E where it is nested in anything; a class of a
   function Z (the function's name and its parameters' types) E, then its name and its discriminator (_0, _1 for the
   second, third of the name in the function); a * first where the class is its unit's own (an unnamed namespace's, a
   function's: g++'s type_info equality then takes the address, not the name). Names and types seen before are written
   as Itanium's substitutions (S_, S0_ ...). A template's instance, a function that is a constructor, a destructor or
   an operator, a parameter's type of another kind: not yet */
struct cl_mg { char *sub[512]; long nsub; };
static char *cl_mg_dup (struct cs_buf *b) { char *r = alloc (b->n + 1); long i = 0; while (i < b->n) { r[i] = b->p[i]; i++; } r[i] = 0; return r; }
static long cl_mg_find (struct cl_mg *m, char *x)
{
  long i = 0;
  while (i < m->nsub) { if (cl_eq (m->sub[i], x)) return i; i++; }
  return -1;
}
static void cl_mg_add (struct cl_mg *m, char *x)
{
  if (cl_mg_find (m, x) >= 0) return;
  if (m->nsub == 512) cl_fail ("the type_info name of a class: more than 512 substitutions", 0);
  m->sub[m->nsub++] = x;
}
/* S_ for the first, then S0_ S1_ ... (base 36, digits then capitals) */
static void cl_mg_ref (struct cs_buf *o, long i)
{
  char d[16];
  long k = 0, v = i - 1;
  cs_b_byte (o, 'S');
  if (i > 0) {
    do { long c = v % 36; d[k++] = c < 10 ? '0' + c : 'A' + c - 10; v /= 36; } while (v);
    while (k) cs_b_byte (o, d[--k]);
  }
  cs_b_byte (o, '_');
}
/* a source name: its length and text */
static void cl_mg_src (struct cs_buf *o, unsigned char *p, long n) { cs_b_ll (o, n); cs_b_bytes (o, p, n); }
/* the parts of a qualified name p (n bytes), split at ::, into v (at most 32) */
static long cl_mg_split (unsigned char *p, long n, unsigned char **v, long *vl, long k)
{
  long i = 0, st = 0;
  while (i <= n) {
    if (i == n || (p[i] == ':' && i + 1 < n && p[i + 1] == ':')) {
      if (i > st) { if (k == 32) cl_fail ("the type_info name of a class: more than 32 names", 0); v[k] = p + st; vl[k] = i - st; k++; }
      i += 2; st = i;
    } else i++;
  }
  return k;
}
/* a nested name of the parts v (k of them, the last the entity's own) into o: the longest prefix seen before as its
   substitution, the rest as source names, each prefix a candidate; cand: the whole a candidate too (a class's, not a
   function's); std first is St, no candidate of its own; N ... E where more than one part is written (or St and one) */
static char *cl_mg_nested (struct cl_mg *m, unsigned char **v, long *vl, long k, int cand, char *cvq, struct cs_buf *o)
{
  struct cs_buf e, w;
  long i = 0, best = -1, bi = 0, st = 0;
  int isstd = k > 1 && vl[0] == 3 && same (v[0], 3, "std");
  char **pre = alloc ((k + 1) * sizeof (char *));
  cs_b_init (&e);
  if (isstd) { cs_b_str (&e, "St"); st = 1; }
  /* the expanded prefixes */
  i = st;
  while (i < k) {
    cl_mg_src (&e, v[i], vl[i]);
    pre[i] = cl_mg_dup (&e);
    i++;
  }
  /* the longest prefix seen before (the whole only where it is a candidate) */
  i = k - (cand ? 1 : 2);
  while (i >= st) { long f = cl_mg_find (m, pre[i]); if (f >= 0) { best = f; bi = i; break; } i--; }
  cs_b_init (&w);
  if (best >= 0 && bi == k - 1 && !(cvq && *cvq)) { cl_mg_ref (o, best); return pre[k - 1]; }
  if (k - st > 1 || (cvq && *cvq)) cs_b_byte (&w, 'N');
  if (cvq) cs_b_str (&w, cvq);
  if (best >= 0) { cl_mg_ref (&w, best); i = bi + 1; }
  else { if (isstd) cs_b_str (&w, "St"); i = st; }
  while (i < k) {
    cl_mg_src (&w, v[i], vl[i]);
    if (i < k - 1 || cand) cl_mg_add (m, pre[i]);
    i++;
  }
  if (k - st > 1 || (cvq && *cvq)) cs_b_byte (&w, 'E');
  cs_b_buf (o, &w);
  return pre[k - 1];
}
static void cl_mg_check_rec (struct cs_rec *r)
{
  long i = 0;
  if (!r->tag && !r->td) cl_fail ("the type_info name of a class without a name", 0);
  /* (M3 step 3: a template's instance is named by its template and its arguments, cl_mg_inst) */
  while (r->tag && !r->tmpl && i < r->tlen) { if (r->tag[i] == '<') cl_fail ("the type_info name of a template's instance (M3)", 0); i++; }
}
/* the parts of the class r's name (not of a function's: its infn stops) */
static long cl_mg_rparts (struct cs_rec *r, unsigned char **v, long *vl)
{
  long k = 0;
  cl_mg_check_rec (r);
  if (r->outer) {
    if (r->outer->infn) cl_fail ("the type_info name of a class nested in a class of a function", 0);
    if (r->outer->tmpl) cl_fail ("not yet: the type_info name of a class nested in a template's instance (Box<int>::Part)", 0);
    k = cl_mg_rparts (r->outer, v, vl);
  }
  else {
    if (r->nsp && r->nsp->flen) k = cl_mg_split (r->nsp->full, r->nsp->flen, v, vl, 0);
    if (r->unnamed) { if (k == 32) cl_fail ("the type_info name of a class: more than 32 names", 0); v[k] = (unsigned char *) "_GLOBAL__N_1"; vl[k] = 12; k++; }
  }
  if (r->tmpl) {
    /* (M3 step 3: an instance's own name is its template's, Box, its arguments after it: cl_mg_inst) */
    if (k == 32) cl_fail ("the type_info name of a class: more than 32 names", 0);
    v[k] = r->tmpl->own; vl[k] = r->tmpl->olen; k++;
  } else if (r->tag) {
    /* (a tag csema keeps qualified, ns::K: its last part) */
    unsigned char *w[32]; long wl[32], n = cl_mg_split (r->tag, r->tlen, w, wl, 0);
    if (k == 32) cl_fail ("the type_info name of a class: more than 32 names", 0);
    v[k] = w[n - 1]; vl[k] = wl[n - 1]; k++;
  } else { v[k] = r->td; vl[k] = r->tdlen; k++; }
  return k;
}
static char *cl_mg_type (struct cl_mg *m, struct cs_ty *t, struct cs_buf *o);
static char *cl_mg_inst (struct cl_mg *m, struct cs_rec *r, unsigned char **v, long *vl, long k, struct cs_buf *o);
static char *cl_mg_class (struct cl_mg *m, struct cs_rec *r, struct cs_buf *o)
{
  unsigned char *v[32]; long vl[32], k;
  if (r->infn) cl_fail ("the type_info name of a parameter of a class of a function", 0);
  k = cl_mg_rparts (r, v, vl);
  if (r->tmpl) return cl_mg_inst (m, r, v, vl, k, o);
  return cl_mg_nested (m, v, vl, k, 1, 0, o);
}
/* (M3 step 3) an instance's template arguments, I ... E: a type as a parameter's type is written, an integer as L, its
   type, its value (n for a minus), E; each type a candidate as it is anywhere */
static char *cl_mg_targs (struct cl_mg *m, struct cs_rec *r, struct cs_buf *o)
{
  struct cs_buf e;
  long i = 0;
  cs_b_init (&e);
  cs_b_byte (o, 'I');
  cs_b_byte (&e, 'I');
  while (i < r->ntargs) {
    struct cx_targ *a = &r->targs[i++];
    if (!a->isval) { cs_b_str (&e, cl_mg_type (m, a->t, o)); continue; }
    {
      struct cs_buf w;
      struct cl_mg scratch = *m;
      cs_b_init (&w);
      cs_b_byte (&w, 'L');
      cl_mg_type (&scratch, a->t, &w);
      if (a->v < 0 && cs_kind (a->t) != TY_BOOL) { cs_b_byte (&w, 'n'); cs_b_ull (&w, (unsigned long long) 0 - (unsigned long long) a->v); }
      else cs_b_ll (&w, a->v);
      cs_b_byte (&w, 'E');
      cs_b_buf (o, &w);
      cs_b_buf (&e, &w);
    }
  }
  cs_b_byte (o, 'E');
  cs_b_byte (&e, 'E');
  return cl_mg_dup (&e);
}
/* (M3 step 3) the instance r of the parts v (k, the last its template's own name): as a nested name, the template's
   name (a candidate) then its arguments, the whole a candidate too; the whole seen before its substitution */
static char *cl_mg_inst (struct cl_mg *m, struct cs_rec *r, unsigned char **v, long *vl, long k, struct cs_buf *o)
{
  struct cs_buf e, w, args;
  long i, best = -1, bi = 0, st = 0;
  int isstd = k > 1 && vl[0] == 3 && same (v[0], 3, "std");
  char **pre = alloc ((k + 1) * sizeof (char *)), *whole;
  cs_b_init (&e);
  if (isstd) { cs_b_str (&e, "St"); st = 1; }
  i = st;
  while (i < k) { cl_mg_src (&e, v[i], vl[i]); pre[i] = cl_mg_dup (&e); i++; }
  /* (the whole, its arguments expanded without a substitution of their own: seen before?) */
  {
    struct cl_mg scratch = *m;
    struct cs_buf u;
    char *x;
    cs_b_init (&u);
    scratch.nsub = 0;
    x = cl_mg_targs (&scratch, r, &u);
    cs_b_init (&w);
    cs_b_str (&w, pre[k - 1]);
    cs_b_str (&w, x);
    whole = cl_mg_dup (&w);
    { long f = cl_mg_find (m, whole); if (f >= 0) { cl_mg_ref (o, f); return whole; } }
  }
  i = k - 1;
  while (i >= st) { long f = cl_mg_find (m, pre[i]); if (f >= 0) { best = f; bi = i; break; } i--; }
  cs_b_init (&w);
  if (k - st > 1) cs_b_byte (&w, 'N');
  if (best >= 0) { cl_mg_ref (&w, best); i = bi + 1; }
  else { if (isstd) cs_b_str (&w, "St"); i = st; }
  while (i < k) { cl_mg_src (&w, v[i], vl[i]); cl_mg_add (m, pre[i]); i++; }
  cs_b_init (&args);
  cl_mg_targs (m, r, &args);
  cs_b_buf (&w, &args);
  cl_mg_add (m, whole);
  if (k - st > 1) cs_b_byte (&w, 'E');
  cs_b_buf (o, &w);
  return whole;
}
static char *cl_mg_type (struct cl_mg *m, struct cs_ty *t, struct cs_buf *o)
{
  struct cs_ty *c = cs_canon (t);
  struct cs_buf e, w;
  char *x = 0, *q = 0;
  int qs = c->q & (Q_CONST | Q_VOLATILE);
  static char *bt[] = { "v", "b", "c", "a", "h", "s", "t", "i", "j", "l", "m", "x", "y", "n", "o" };
  cs_b_init (&w);
  if (qs) {
    /* (a qualified type: V K, then the type; itself a candidate) */
    struct cs_buf u;
    struct cs_ty *un = cs_unqual (c);
    cs_b_init (&e);
    if (qs & Q_VOLATILE) cs_b_byte (&e, 'V');
    if (qs & Q_CONST) cs_b_byte (&e, 'K');
    cs_b_init (&u);
    x = cl_mg_type (m, un, &u);
    cs_b_str (&e, x);
    q = cl_mg_dup (&e);
    { long f = cl_mg_find (m, q); if (f >= 0) { cl_mg_ref (o, f); return q; } }
    if (qs & Q_VOLATILE) cs_b_byte (o, 'V');
    if (qs & Q_CONST) cs_b_byte (o, 'K');
    cs_b_buf (o, &u);
    cl_mg_add (m, q);
    return q;
  }
  if (c->k >= TY_VOID && c->k <= TY_UINT128) { cs_b_str (o, bt[c->k]); return bt[c->k]; }
  if (c->k == TY_FLOAT) { cs_b_byte (o, 'f'); return "f"; }
  if (c->k == TY_DOUBLE) { cs_b_byte (o, 'd'); return "d"; }
  if (c->k == TY_LDOUBLE) { cs_b_byte (o, 'e'); return "e"; }
  if ((c->k == TY_STRUCT || c->k == TY_UNION || c->k == TY_ENUM) && c->rec) return cl_mg_class (m, c->rec, o);
  if (c->k == TY_PTR) {
    struct cs_buf u;
    char *y;
    cs_b_init (&e);
    cs_b_byte (&e, c->ref == 1 ? 'R' : c->ref == 2 ? 'O' : 'P');
    cs_b_init (&u);
    y = cl_mg_type (m, c->to, &u);
    cs_b_str (&e, y);
    x = cl_mg_dup (&e);
    { long f = cl_mg_find (m, x); if (f >= 0) { cl_mg_ref (o, f); return x; } }
    cs_b_byte (o, c->ref == 1 ? 'R' : c->ref == 2 ? 'O' : 'P');
    cs_b_buf (o, &u);
    cl_mg_add (m, x);
    return x;
  }
  cl_fail ("the type_info name of a class of a function whose parameter's type is of this kind", cl_join (cl_ct (t)));
  return 0;
}
/* a class of the function f: Z, f's name (N ... E for a method, K first for a const one; L for a static function of the
   global namespace) and its parameters' types (none for main and a function of C's linkage; v for none), E */
static void cl_mg_local (struct cl_mg *m, struct cs_rec *r, struct cs_buf *o)
{
  struct cs_decl *f = r->infn;
  unsigned char *v[32]; long vl[32], k = 0, i, disc = 0;
  cs_b_byte (o, 'Z');
  if (f->mkind == 2 || f->mkind == 3 || f->conv || (f->nlen > 8 && same (f->name, 8, "operator"))) cl_fail ("the type_info name of a class of a constructor, destructor or operator", 0);
  if (f->cls) {
    k = cl_mg_rparts (f->cls, v, vl);
    { unsigned char *w[32]; long wl[32], n = cl_mg_split (f->name, f->nlen, w, wl, 0); v[k] = w[n - 1]; vl[k] = wl[n - 1]; k++; }
    cl_mg_nested (m, v, vl, k, 0, f->mconst ? "K" : "", o);
  } else {
    k = cl_mg_split (f->name, f->nlen, v, vl, 0);
    if (k == 1) { if (f->sc == SC_STATIC) cs_b_byte (o, 'L'); cl_mg_src (o, v[0], vl[0]); }
    else { if (f->sc == SC_STATIC) cl_fail ("the type_info name of a class of a static function of a namespace", 0); cl_mg_nested (m, v, vl, k, 0, 0, o); }
  }
  if (!f->clink) {
    struct cs_ty *ft = cs_canon (f->t);
    if (!ft->np) cs_b_byte (o, 'v');
    for (i = 0; i < ft->np; i++) cl_mg_type (m, ft->ps[i], o);
    if (ft->var) cs_b_byte (o, 'z');
  }
  cs_b_byte (o, 'E');
  { unsigned char *w[32]; long wl[32], n = cl_mg_split (r->tag ? r->tag : r->td, r->tag ? r->tlen : r->tdlen, w, wl, 0); cl_mg_src (o, w[n - 1], wl[n - 1]); }
  /* (the discriminator: the count of the function's earlier classes of the name, the first none, then _0 _1 ..., __10_ on) */
  for (i = 0; i < f->ntags && f->tags[i] != r; i++) {
    struct cs_rec *y = f->tags[i];
    long b = 0;
    if (!y->tag || !r->tag || y->tlen != r->tlen) continue;
    while (b < y->tlen && y->tag[b] == r->tag[b]) b++;
    if (b == y->tlen) disc++;
  }
  if (disc) {
    if (disc - 1 < 10) { cs_b_byte (o, '_'); cs_b_ll (o, disc - 1); }
    else { cs_b_str (o, "__"); cs_b_ll (o, disc - 1); cs_b_byte (o, '_'); }
  }
}
static int cl_mg_own (struct cs_rec *r) { while (r) { if (r->unnamed || r->infn) return 1; r = r->outer; } return 0; }
static char *cl_ti_name (struct cs_rec *r)
{
  struct cl_mg m;
  struct cs_buf o;
  m.nsub = 0;
  cs_b_init (&o);
  if (cl_mg_own (r)) cs_b_byte (&o, '*');
  cl_mg_check_rec (r);
  if (r->infn && !r->outer) cl_mg_local (&m, r, &o);
  else cl_mg_class (&m, r, &o);
  cs_b_byte (&o, 0);
  return (char *) o.p;
}
static void cl_record_node (char *tag, struct cs_rec *d, char *kind)
{
  struct cl_list *x = cl_l ();
  struct cs_field *fds[4096];
  long nf = 0, i = 0, pad = 0;
  long long zalign = 0, alnv = 0;
  int hasal = 0;
  struct cs_field *f;
  char *name = cl_get (&C->tagname, tag);
  if (d) { f = d->first; while (f) { if (nf < 4096 && !f->isbase) { fds[nf] = f; nf++; } f = f->nxt; } }
  while (nf > 0 && fds[nf - 1]->width == 0 && !(fds[nf - 1]->name && fds[nf - 1]->nlen)) {
    char *t = cl_join (cl_ct (fds[nf - 1]->t));
    long sz = 0;
    if (cl_eq (t, "char") || cl_eq (t, "i8") || cl_eq (t, "u8")) sz = 1;
    else if (cl_eq (t, "short") || cl_eq (t, "i16") || cl_eq (t, "u16")) sz = 2;
    else if (cl_eq (t, "int") || cl_eq (t, "i32") || cl_eq (t, "u32")) sz = 4;
    else if (cl_eq (t, "i64") || cl_eq (t, "u64")) sz = 8;
    else if (cl_eq (t, "long")) sz = C->target == 3 ? 4 : 8;
    else cl_fail ("a bitfield of width 0 of a", t);
    if (sz > zalign) zalign = sz;
    nf--;
  }
  /* (C++, Q16: its nested types' places among its fields, each as many fields before it as the class declares) */
  if (d && d->hasnest) {
    struct cs_inner *in = d->in_first;
    long k = 0;
    while (in) {
      if (in->f) k++;
      else if (in->r && in->r->outer == d && in->r->tag) {
        in->r->nestat = k;
        if (C->nnest == C->roomnest) {
          long m = C->roomnest * 2 + 16, q = 0;
          struct cs_rec **a = alloc (m * sizeof (struct cs_rec *));
          while (q < C->nnest) { a[q] = C->nest[q]; q++; }
          C->nest = a;
          C->roomnest = m;
        }
        C->nest[C->nnest] = in->r;
        C->nnest = C->nnest + 1;
      }
      in = in->nxt;
    }
  }
  if (d && (d->nmeth || d->nsdat || d->hasnest)) cl_set (&C->recfld, name);
  if (d && d->hasaln) { alnv = d->alnmax; hasal = 1; }
  if (d && d->tdalign) { if (!hasal || d->tdalign > alnv) alnv = d->tdalign; hasal = 1; }
  if (zalign) { if (!hasal || zalign > alnv) alnv = zalign; hasal = 1; }
  cl_w (x, kind);
  /* (a packed record, C's packed attribute after its braces: packed right after its kind) */
  if (d && d->packed) cl_push (x, cl_n ("packed"));
  if (hasal) cl_push (x, cl_n1 ("align", cl_num_node (alnv)));
  /* (C++, Q23: where the program has dynamic cast or typeid, a class ttpc makes a type_info of has its Itanium name, as
     g++'s name (): typeinfo name / 13status_window, right after its kind) */
  if (d && cs_rtti_used && d->tiwant) cl_push (x, cl_n1 ("typeinfo name", cl_n (cl_ti_name (d))));
  /* (C++, M2 Q18, the user's "b, L1": its base class after its kind, base / Shape; a base POD for layout keeps its tail
     padding: base / whole / A1) */
  /* (M2 Q21 (a): a node base for each base, in their order) */
  if (d && d->base) {
    int bk = 0;
    while (bk < d->nbase) {
      struct cl_list *y = cl_l ();
      /* (Q22 (batch 3, 12-29's Q1): a virtual base, the mark virtual first: base / virtual / private / B) */
      if (d->bvirt[bk]) cl_push (y, cl_n ("virtual"));
      /* (M2 Q24 (a): a private or protected base, the mark first: base / private / Counter) */
      if (d->baccs[bk]) cl_push (y, cl_n (d->baccs[bk] == 1 ? "protected" : "private"));
      if (d->bfld[bk]->bwhole && d->bases[bk]->first) cl_push (y, cl_n ("whole"));
      cl_ctype (d->bfld[bk]->t, y);
      cl_push (x, cl_nl ("base", y));
      bk++;
    }
  }
  while (i < nf) {
    struct cl_list *y = cl_l ();
    char *fnm;
    cl_nest_at (x, d, i, 0);
    cl_statics_at (x, d, i, 0);
    f = fds[i];
    /* (C++, Q15 (b): a field that is not public, private or protected first) */
    if (f->acc) cl_push (y, cl_n (f->acc == 1 ? "protected" : "private"));
    {
      /* (and a field whose type is a typedef aligned more than its type: arm's __jmp_buf, int [64]
         aligned (8), in struct __jmp_buf_tag, gcc's 392 bytes; ff names the typedef's type) */
      long long fal = f->hasaln ? f->alnmax : 0;
      struct cs_ty *s = f->t;
      while (s && cs_sugar (s)) {
        if (s->k == TY_TYPEDEF && s->algn) { if (s->algn > fal && s->algn > cs_ty_align (s->to)) fal = s->algn; break; }
        s = s->to;
      }
      /* (a packed field, C's packed attribute: packed first, then its align) */
      if (f->packed) cl_push (y, cl_n ("packed"));
      if (fal) cl_push (y, cl_n1 ("align", cl_num_node (fal)));
    }
    cl_ctype (f->t, y);
    if (f->width >= 0) {
      if (f->width == 0) cl_fail ("a bitfield of width 0", 0);
      cl_push (y, cl_num_node (f->width));
    }
    if (f->name && f->nlen) fnm = cl_cat (cl_ffname (cl_copy (f->name, f->nlen)), ":");
    else if (f->width >= 0) { pad++; fnm = cl_cat3 ("padding ", cl_num (pad), ":"); }
    else fnm = ":";
    if (d && (d->nmeth || d->nsdat || d->hasnest)) cl_set (&C->recfld, cl_cat3 (name, "|", fnm));
    cl_push (x, cl_nl (fnm, y));
    i++;
  }
  cl_nest_at (x, d, nf, 1);
  cl_statics_at (x, d, nf, 1);
  /* (C++, M3 step 3, the user's 5 (a): an instance's full name where its name is cut, a comment of lines of at most 255
     bytes, each cut after a ", " and ending at its comma; on the page right before the class (the master, 2027-01-02:
     ttpc takes no comment among a struct's children)) */
  struct node *fullc = 0;
  if (d && d->lname) {
    struct cl_list *y = cl_l ();
    long at = 0;
    while (at < d->lnlen) {
      long e = d->lnlen, j = at;
      if (e - at > 255) { e = at; while (j + 1 < d->lnlen && j + 2 - at <= 255) { if (d->lname[j] == ',' && d->lname[j + 1] == ' ') e = j + 2; j++; } if (e == at) e = at + 255; }
      /* (a line cut after a ", " ends at its comma: the space is left out, and a reader puts it back between lines) */
      cl_push (y, cl_n (cl_copy (d->lname + at, e < d->lnlen && d->lname[e - 1] == ' ' ? e - at - 1 : e - at)));
      at = e;
    }
    fullc = cl_nl ("comment", y);
  }
  /* (C++: its methods that something reached, after its fields, in their order) */
  i = 0;
  while (d && i < d->nmeth) {
    /* (a method the record's unit declares and another unit defines out of the class: that one's body, the definition
       the page has by its name (plan's "the body moves under S"; it was left out, and without a virtual one the class had
       no slot for it, or no vptr)) */
    if (!d->meth[i]->mnode && d->meth[i]->mkey) {
      struct cs_decl *o = cl_get (&C->fn, d->meth[i]->mkey);
      if (o && o != d->meth[i] && o->cls && o->mnode) d->meth[i]->mnode = o->mnode;
    }
    if (d->meth[i]->mnode) cl_push (x, d->meth[i]->mnode);
    else if (d->meth[i]->mdel && d->meth[i]->mimpl == 1) ;  /* (the constructor C++ makes deleted: not written, cx_dflt_blocked) */
    else if (d->meth[i]->mdel) cl_push (x, cl_deleted (d->meth[i]));
    /* (M2 Q20 (a): a pure virtual function without a body, in a dynamic class: as a deleted one, marked virtual and
       pure, no body: its vtable's slot is ttpc's) */
    else if (d->meth[i]->mpure && !d->meth[i]->mdef && d->dyn) cl_push (x, cl_deleted (d->meth[i]));
    i++;
  }
  if (d) d->clkids = x->n;
  {
    struct node *rn = cl_nl (cl_cat (name, ":"), x);
    /* (C++, Q15: its friends, named when the page is known, cl_friends_out) */
    if (d && d->fr1) {
      if (C->nfr == C->roomfr) {
        long m = C->roomfr * 2 + 16, q = 0;
        struct cs_rec **a = alloc (m * sizeof (struct cs_rec *));
        struct node **b = alloc (m * sizeof (struct node *));
        while (q < C->nfr) { a[q] = C->frrec[q]; b[q] = C->frnode[q]; q++; }
        C->frrec = a;
        C->frnode = b;
        C->roomfr = m;
      }
      C->frrec[C->nfr] = d;
      C->frnode[C->nfr] = rn;
      C->nfr = C->nfr + 1;
    }
    cl_unshift1 (&C->types, rn);
    if (fullc) cl_unshift1 (&C->types, fullc);
  }
}
/* (C++, Q15 (b): a node friend last in each record with friends, its friends that the page has, by their names there: a
   function's, a class's, a method's (its class's name, ::, its own)) */
static void cl_friends_out (void)
{
  long i = 0;
  while (i < C->nfr) {
    struct cs_rec *r = C->frrec[i];
    struct node *rn = C->frnode[i];
    struct cl_list *x = cl_l ();
    struct cs_friend *f = r->fr1;
    long q;
    while (f) {
      char *nm = 0, *rnm;
      if (f->k == 1 && f->d) {
        char *k = cl_dn (f->d);
        if (cl_get (&C->fn, k) && cl_val (&C->done, k) && !cl_val (&C->left_out, cl_ffname (k))) nm = cl_ffname (k);
      } else if (f->k == 2 && f->r && (rnm = cl_rname (f->r))) {
        char *key = cl_cat3 (cl_rec_kind (f->r), " ", rnm);
        if (cl_val (&C->wanttag, key)) nm = cl_get (&C->tagname, key);
      } else if (f->k == 3 && f->d && f->d->mnode && (rnm = cl_rname (f->r))) {
        char *tn = cl_get (&C->tagname, cl_cat3 (cl_rec_kind (f->r), " ", rnm));
        if (tn) nm = cl_cat3 (tn, "::", cl_vmeth (f->d));
      }
      q = 0;
      while (nm && q < x->n) { if (cl_eq (cl_txt (x->v[q]), nm)) nm = 0; q++; }
      if (nm) cl_push (x, cl_n (nm));
      f = f->nxt;
    }
    if (x->n) {
      if (rn->count >= 255) cl_fail ("a struct with more than 254 members and friends:", cl_txt (rn));
      nd_add (rn, cl_nl ("friend", x));
    }
    i++;
  }
}
/* (C++, Q16 (b): each nested type's node, written on the page by its full name (List::Node:), moved under its class's
   node at its place, by its own name (Node:), a mark private or protected first where it is not public; ttpc moves it
   back to the page by its full name. all's first *nt nodes are the types) */
static void cl_nest_types (struct cl_list *all, long *nt)
{
  struct cl_map at;
  struct node **outs, **ins;
  long *pos, n = 0, i = 0, w = 0, k;
  if (!C->nnest) return;
  at.tab = 0; at.count = 0;
  outs = alloc ((C->nnest + 1) * sizeof (struct node *));
  ins = alloc ((C->nnest + 1) * sizeof (struct node *));
  pos = alloc ((C->nnest + 1) * sizeof (long));
  while (i < *nt) { cl_put (&at, cl_txt (all->v[i]), all->v[i]); i++; }
  i = 0;
  while (i < C->nnest) {
    struct cs_rec *r = C->nest[i];
    char *rn = cl_rname (r), *on = cl_rname (r->outer), *nm, *onm, *own;
    struct node *x, *o;
    nm = rn ? cl_get (&C->tagname, cl_cat3 (cl_rec_kind (r), " ", rn)) : 0;
    x = nm ? cl_get (&at, cl_cat (nm, ":")) : 0;
    i++;
    if (!x) continue;
    onm = on ? cl_get (&C->tagname, cl_cat3 (cl_rec_kind (r->outer), " ", on)) : 0;
    o = onm ? cl_get (&at, cl_cat (onm, ":")) : 0;
    if (!o) cl_fail ("a nested type whose class is not written:", nm);
    if (r->nestat >= 0) cl_fail ("a nested type whose place in its class is not known:", nm);
    own = cl_cat (onm, "::");
    if (!cl_starts (nm, own) || !nm[cstrlen (own)]) cl_fail ("a nested type whose name is not its class's and its own:", nm);
    own = nm + cstrlen (own);
    x->text = (unsigned char *) cl_cat (own, ":");
    x->len = cstrlen ((char *) x->text);
    if (r->racc) {
      struct cl_list *y = cl_l ();
      cl_push (y, cl_n (r->racc == 1 ? "protected" : "private"));
      k = 0;
      while (k < x->count) { cl_push (y, x->kids[k]); k++; }
      x->count = 0;
      cl_add_all (x, y);
    }
    outs[n] = o;
    ins[n] = x;
    pos[n] = 0 - 1 - r->nestat;
    n++;
  }
  /* (each class's own count of children as cl_record_node made them, its friend node after them) */
  i = 0;
  while (i < n) {
    struct node *o = outs[i];
    struct cs_rec *r = 0;
    long q = 0;
    while (q < C->nnest) { if (C->nest[q]->outer && (struct node *) cl_get (&at, cl_cat (cl_get (&C->tagname, cl_cat3 (cl_rec_kind (C->nest[q]->outer), " ", cl_rname (C->nest[q]->outer))), ":")) == o) r = C->nest[q]->outer; q++; }
    if (!r || !(o->count == r->clkids || (o->count == r->clkids + 1 && cl_is (o->kids[o->count - 1], "friend")))) cl_fail ("words: a class's node of other children than its members:", cl_txt (o));
    i++;
  }
  /* (the last place first, so that the places before stay; one place: the class's order) */
  for (;;) {
    long best = 0 - 1;
    struct cl_list *y;
    struct node *o;
    i = 0;
    while (i < n) { if (ins[i] && (best < 0 || pos[i] >= pos[best])) best = i; i++; }
    if (best < 0) break;
    o = outs[best];
    y = cl_l ();
    k = 0;
    while (k < o->count) { if (k == pos[best]) cl_push (y, ins[best]); cl_push (y, o->kids[k]); k++; }
    if (pos[best] >= o->count) cl_push (y, ins[best]);
    if (y->n > 255) cl_fail ("a class with more than 255 members, its nested types counted:", cl_txt (o));
    o->count = 0;
    cl_add_all (o, y);
    ins[best] = 0;
  }
  /* (the page's types without the moved ones) */
  w = 0;
  i = 0;
  n = *nt;
  while (i < all->n) {
    struct node *x = all->v[i];
    int moved = 0;
    if (i < n) {
      long q = 0;
      while (q < C->nnest) {
        struct cs_rec *r = C->nest[q];
        char *rn = cl_rname (r), *nm = rn ? cl_get (&C->tagname, cl_cat3 (cl_rec_kind (r), " ", rn)) : 0;
        if (nm && cl_get (&at, cl_cat (nm, ":")) == x) moved = 1;
        q++;
      }
    }
    if (!moved) { all->v[w] = x; w++; }
    else (*nt)--;
    i++;
  }
  all->n = w;
}
static void cl_enum_node (char *tag, struct cs_rec *d)
{
  struct cl_list *x = cl_l (), *e = cl_l ();
  char *name = cl_get (&C->tagname, tag);
  long i = 0;
  if (!name) {
    /* its name, where no ctype gave it yet */
    char *nm = tag + 5;
    if (cl_has (&C->var, nm) || cl_has (&C->fn, nm) || cl_has (&C->alias, nm) || cl_has (&C->enumval, nm) || cl_val (&C->localname, nm) || cl_is_fieldname (cl_ffname (nm)) || cl_val (&C->treedefs, cl_ffname (nm)) || cl_val (&C->asmname, nm)) {
      name = cl_cat (nm, " enum");
      if (C->treedefs.count) name = cl_cat (name, " prog");
    }
    else name = cl_ffname (nm);
    cl_put (&C->tagname, tag, name);
  }
  cl_w (x, "enum");
  /* (Q14's 3a: its underlying type, where the source writes one, as a type run after enum) */
  if (d->fixed) cl_ctype (d->fixed, x);
  while (i < d->nenums) {
    struct cs_decl *c = d->enums[i];
    char *nn;
    struct node *k;
    if (d->scoped || d->outer) {
      /* (Q14's 1b: a scoped enum's constant under its own name; each use names it by the enum's name and ::, Color::red;
         Q16's 2: a class's unscoped enum's too, List::Kind::big) */
      char *dn = cl_dn (c), *own = dn;
      struct cl_list *refs = cl_get (&C->enumref, dn);
      long q = 0;
      while (dn[q]) { if (dn[q] == ':' && dn[q + 1] == ':') own = dn + q + 2; q++; }
      nn = cl_ffname (own);
      if (refs) {
        char *full = cl_cat3 (name, "::", nn);
        q = 0;
        while (q < refs->n) { refs->v[q]->text = (unsigned char *) full; refs->v[q]->len = cstrlen (full); q++; }
      }
    } else cl_enum_rename (cl_dn (c), &nn);
    k = cl_n (cl_cat (nn, ":"));
    if (c->hasinit) { if (c->uns) nd_add (k, cl_n (cl_unum ((unsigned long long) c->val))); else nd_add (k, cl_num_node (c->val)); }
    cl_push (e, k);
    i++;
  }
  cl_grouped (254, e, x);
  cl_unshift1 (&C->types, cl_nl (cl_cat (name, ":"), x));
}
/* a program's record that is the tree's own (same fields, same layout, as glibc's headers give it): the tree's
   name, not a copy named prog, so that a value of it passes between the program and the tree (testdiv's div_t,
   which div' returns; inet_ntoa's struct in_addr): its copy left out, every node of the prog name renamed */
static int cl_same_node (struct node *a, struct node *b, struct cl_map *ren)
{
  long i = 0;
  char *t = cl_txt (a), *r = cl_get (ren, t);
  if (r) t = r;
  if (!cl_eq (t, cl_txt (b)) || a->count != b->count) return 0;
  while (i < a->count) { if (!cl_same_node (a->kids[i], b->kids[i], ren)) return 0; i++; }
  return 1;
}
static void cl_rename_nodes (struct node *n, struct cl_map *ren)
{
  long i = 0;
  char *r = cl_get (ren, cl_txt (n));
  if (r) { n->text = (unsigned char *) r; n->len = cstrlen (r); }
  while (i < n->count) { cl_rename_nodes (n->kids[i], ren); i++; }
}
/* (b)'s copies: the program's record and the tree's of each the same layout, their fields' types in order (their
   names may differ); else csema stops: a copy between them would be wrong */
static struct node *cl_rc_rec_of (char *nm)
{
  long i = 0;
  struct node *t = cl_get (&C->treerecn, nm);
  if (t) return t;
  while (i < C->types.n) { if (cl_eq (cl_no_colon (cl_txt (C->types.v[i])), nm)) return C->types.v[i]; i++; }
  return 0;
}
static int cl_rc_same_layout (struct node *a, struct node *b)
{
  long i = 0;
  struct cl_map none;
  none.tab = 0; none.count = 0;
  if (!a || !b || a->count != b->count) return 0;
  while (i < a->count) {
    struct node *x = a->kids[i], *y = b->kids[i];
    long j = 0;
    if (cl_ends_colon (cl_txt (x)) != cl_ends_colon (cl_txt (y))) return 0;
    if (!cl_ends_colon (cl_txt (x)) && !cl_eq (cl_txt (x), cl_txt (y))) return 0;
    if (x->count != y->count) return 0;
    while (j < x->count) { if (!cl_same_node (x->kids[j], y->kids[j], &none)) return 0; j++; }
    i++;
  }
  return 1;
}
static void cl_rc_check (void)
{
  long i = 0;
  while (i + 1 < C->rcpairs.n) {
    char *a = cl_txt (C->rcpairs.v[i]), *b = cl_txt (C->rcpairs.v[i + 1]);
    if (!cl_rc_same_layout (cl_rc_rec_of (a), cl_rc_rec_of (b)))
      cl_fail (cl_cat3 (cl_cat3 ("a record by value between the program and its tree of another layout: ", a, " and "), b, ""), 0);
    i += 2;
  }
}
static void cl_tree_types (void)
{
  struct cl_map ren;
  long i, w, more = 1;
  ren.tab = 0; ren.count = 0;
  while (more) {
    more = 0;
    i = 0;
    while (i < C->types.n) {
      struct node *x = C->types.v[i];
      char *nm = cl_no_colon (cl_txt (x)), *base, *cand[2];
      long k = cstrlen (nm), c = 0, j;
      if (cl_get (&ren, nm)) { i++; continue; }
      /* (a record the program names as the tree does, an anonymous one named for its place, __mbstate_t __value of
         the tree's __mbstate_t: the tree's, its copy left out, where it is the same) */
      if (cl_get (&C->treerecn, nm)) {
        if (cl_same_node (x, cl_get (&C->treerecn, nm), &ren)) { cl_put (&ren, nm, nm); more = 1; }
        i++;
        continue;
      }
      if (k > 5 && cl_ends (nm, " prog")) {
        base = cl_copy ((unsigned char *) nm, k - 5);
        cand[0] = base;
        /* (and without its kind word: the tree names a typedef's record by the typedef, div_t) */
        j = cstrlen (base);
        while (j > 0 && base[j - 1] != ' ') j--;
        cand[1] = j > 0 && (cl_eq (base + j, "struct") || cl_eq (base + j, "union")) ? cl_copy ((unsigned char *) base, j - 1) : 0;
      } else {
        /* (a record the program names plainly, where the tree has it with its kind word: struct in_addr, the tree's
           in_addr struct (in_addr is a field's name there), inet_ntoa's parameter) */
        cand[0] = cl_cat (nm, " struct");
        cand[1] = cl_cat (nm, " union");
      }
      while (c < 2) {
        struct node *t = cand[c] ? cl_get (&C->treerecn, cand[c]) : 0;
        if (t) {
          struct node *a = cl_n (cl_cat (cand[c], ":"));
          a->kids = x->kids; a->count = x->count;
          if (cl_same_node (a, t, &ren)) { cl_put (&ren, nm, cand[c]); more = 1; break; }
        }
        c++;
      }
      i++;
    }
  }
  if (!ren.count) return;
  i = 0; w = 0;
  while (i < C->types.n) {
    if (!cl_get (&ren, cl_no_colon (cl_txt (C->types.v[i])))) { cl_rename_nodes (C->types.v[i], &ren); C->types.v[w] = C->types.v[i]; w++; }
    i++;
  }
  C->types.n = w;
  i = 0;
  while (i < C->out.n) { cl_rename_nodes (C->out.v[i], &ren); i++; }
}
static void cl_types_all (void)
{
  long i;
  for (;;) {
    long nt;
    char **keys;
    int fresh = 0;
    cl_enter (0);
    while (C->fndone < C->nfnt) {
      char *name = C->fnt_name[C->fndone];
      struct cs_ty *f = C->fnt_ty[C->fndone];
      struct cl_list *x = cl_l ();
      long p = 0;
      C->fndone = C->fndone + 1;
      if (f->pcs) cl_w (x, "base pcs");
      cl_w (x, "function");
      cl_ctype (f->to, x);
      while (p < f->np) {
        cl_push (x, cl_nl (cl_cat3 ("p", cl_num (p + 1), ":"), cl_ct (f->ps[p])));
        p++;
      }
      if (f->var) cl_push (x, cl_n ("..."));
      cl_push (&C->types, cl_nl (cl_cat (name, ":"), x));
    }
    for (;;) {
      struct cl_map *pending;
      int any = 0;
      keys = cl_keys (&C->wanttag, &nt);
      i = 0;
      (void) pending;
      while (i < nt) {
        char *tag = keys[i];
        if (!cl_val (&C->tdone, tag)) {
          struct cs_rec *r = cl_get (&C->rec, tag), *e = cl_get (&C->enumd, tag);
          any = 1;
          cl_set (&C->tdone, tag);
          /* (its fields' types as its unit has them) */
          cl_enter (cl_get (&C->recunit, tag));
          C->cur_tag = tag;
          /* (a record the program only declares and its tree defines: the tree's) */
          if (C->program && !r && (cl_starts (tag, "struct ") || cl_starts (tag, "union "))) {
            char *nm = cl_starts (tag, "struct ") ? tag + 7 : tag + 6;
            char *fnm = cl_get (&C->tagname, tag);
            long q = 0;
            int plain = cl_alpha (nm[0]);
            while (nm[q]) { if (!cl_alpha (nm[q]) && !cl_digit (nm[q])) plain = 0; q++; }
            if (plain && fnm && cl_val (&C->treerec, fnm)) { i++; continue; }
          }
          /* (a function's own record, libtasn1's struct vet { ...; struct vet *next, *prev; } in _asn1_ordering_set:
             its fields' tags are that function's too, struct vet its own vet _asn1_ordering_set, not another
             function's vet: ttpc "unknown name: next" through p_vet->prev->next) */
          {
          char *ofn = cl_get (&C->ownfnof, tag), *savefn = C->cur_fn;
          if (ofn) C->cur_fn = ofn;
          if (cl_starts (tag, "enum ") && !r) { if (e) cl_enum_node (tag, e); }
          else if (r) cl_record_node (tag, r, cl_starts (tag, "union ") ? "union" : "struct");
          else if (cl_starts (tag, "struct ")) cl_record_node (tag, 0, "struct");
          else if (cl_starts (tag, "union ")) cl_record_node (tag, 0, "union");
          C->cur_fn = savefn;
          }
        }
        i++;
      }
      if (!any) break;
    }
    cl_enter (0);
    if (C->fndone < C->nfnt) fresh = 1;
    keys = cl_keys (&C->wanttag, &nt);
    i = 0;
    while (i < nt) { if (!cl_val (&C->tdone, keys[i])) fresh = 1; i++; }
    if (!fresh) break;
  }
}
/* ---- the text ---- */
static void cl_escape (struct cs_buf *b, char *s)
{
  long n = cstrlen (s), i = 0;
  if (!n) { cs_b_str (b, "\\e"); return; }
  while (i < n) {
    unsigned char c = s[i];
    if (c == '\\') cs_b_str (b, "\\\\");
    else if (c == '\n') cs_b_str (b, "\\n");
    else if (c < 0x20 || c == 0x7f) { cs_b_str (b, "\\x"); cs_b_byte (b, "0123456789abcdef"[c >> 4]); cs_b_byte (b, "0123456789abcdef"[c & 15]); }
    else if (c == ' ' && (i == 0 || i == n - 1)) cs_b_str (b, "\\x20");
    else cs_b_byte (b, c);
    i++;
  }
}
static void cl_write_txt (struct node *n, long depth)
{
  struct cs_buf b;
  long i = 0;
  cs_b_init (&b);
  while (i < depth) { cs_b_str (&b, "  "); i++; }
  cl_escape (&b, (char *) n->text);
  cs_b_byte (&b, '\n');
  out_bytes (b.p, b.n);
  i = 0;
  while (i < n->count) { cl_write_txt (n->kids[i], depth + 1); i++; }
}
static struct node *cl_group (char *name, struct cl_list *n)
{
  struct cl_list *y = cl_l ();
  cl_layers (n, y);
  return cl_nl (cl_cat (name, ":"), y);
}
static void cl_reserve_form (char *s)
{
  long i = 0, n = cstrlen (s);
  if (n < 2 || s[n - 1] != ':' || !cl_alpha (s[0])) return;
  while (i < n - 1) { if (!cl_alpha (s[i]) && !cl_digit (s[i])) return; i++; }
  cl_set (&C->reserved, cl_no_colon (s));
}
/* (x86_64gnu.ff's forms, a name: without a name: under it; else what is under it, in c2ff.pl's order) */
static void cl_reserve_gnu (struct node *root)
{
  long j = 0;
  while (j < root->count) {
    struct node *x = root->kids[j];
    char *s = cl_copy (x->text, x->len);
    long i = 0, n = cstrlen (s);
    int form = n >= 2 && s[n - 1] == ':' && s[0] >= 'a' && s[0] <= 'z';
    while (form && i < n - 1) { if (!cl_alpha (s[i]) && !cl_digit (s[i])) form = 0; i++; }
    i = 0;
    while (form && i < x->count) { char *k = cl_copy (x->kids[i]->text, x->kids[i]->len); long m = cstrlen (k); if (m && k[m - 1] == ':') form = 0; i++; }
    if (form) cl_reserve_form (s);
    else cl_reserve_gnu (x);
    j++;
  }
}
/* the shared page's names: its nodes copied, each text a C string */
static struct node *cl_copy_tree (struct node *n)
{
  struct node *c = cl_n (cl_copy (n->text, n->len));
  long i = 0;
  while (i < n->count) { nd_add (c, cl_copy_tree (n->kids[i])); i++; }
  return c;
}
static void cl_read_shared (void)
{
  long n;
  unsigned char *p;
  struct node *root;
  static char *w[] = { "char", "short", "int", "long", "i8", "i16", "i32", "i64", "u8", "u16", "u32", "u64", "i128", "u128", "float16", "bfloat16", "short fract", "fract", "long fract", "short accum", "accum", "long accum", "unsigned short fract", "unsigned fract", "unsigned long fract", "unsigned short accum", "unsigned accum", "unsigned long accum", "sat short fract", "sat fract", "sat long fract", "sat short accum", "sat accum", "sat long accum", "sat unsigned short fract", "sat unsigned fract", "sat unsigned long fract", "sat unsigned short accum", "sat unsigned accum", "sat unsigned long accum", "void", "type", "va_list", "float", "double", "long double", "float128",
    /* (and the complex types: address / complex float, a pointer to one, was void * pointer then complex float:
       test-tgmath2's __typeof__ (rettype) *ptype) */
    "complex float", "complex double", "complex long double", "complex float128", "complex float16", 0 };
  long i = 0;
  while (w[i]) { cl_make (&C->word, w[i])->num = 1; i++; }
  p = cp_file (C->shared, &n);
  root = cp_read_ff (p, n);
  cl_typenames (cl_copy_tree (root));
}
static struct node *cl_kid_named (struct node *n, char *s)
{
  long i = 0;
  while (i < n->count) { if (same (n->kids[i]->text, n->kids[i]->len, s)) return n->kids[i]; i++; }
  return 0;
}
/* --target (and riscv64's): the names of the registers group of its section in shared.ff (riscv64's its own,
   cl_reserve) and the instruction forms of its instruction groups there (each group's name: children), on
   x86_64 x86_64gnu.ff's forms too: a C name that is one is name' (the user's choice, 2026-11-20: every
   target's, as arm's and x86_64's were; s2ff's asm names the same, from these very groups: s2ff.c's
   s2ff_insgroups and gen/S2ffRes.pm, which list them as here) */
static char *cl_insgroups_rv[] = { "integer:", "system:", "atomic:", "float:", "vector:", "compressed:", 0 };
static char *cl_insgroups_x86[] = { "alu1:", "alu2:", "move:", "unary:", "shift1:", "shift2:", "bit:", "branch:", "set:", "cmov:", "stack:", "atomic:", "system:", "sse:", 0 };
static char *cl_insgroups_a64[] = { "integer:", "branch:", "system:", "memory:", "atomic:", "float:", "vector:", "sve:", "sme:", 0 };
static char *cl_insgroups_arm[] = { "data:", "data2:", "shifts:", "multiply:", "bits:", "memory:", "atomic:", "branch:", "system:", "vfp:", "a32x:", 0 };
static void cl_reserve_target (void)
{
  long n, i = 0, q = 0;
  unsigned char *p = cp_file (C->shared, &n);
  struct node *root = cp_read_ff (p, n), *sh = cl_kid_named (root, "shared:"), *sec, *regs;
  char *t = cs_pick (C->target == 1, "x86_64:", cs_pick (C->target == 2, "aarch64:", cs_pick (C->target == 3, "arm:", "riscv64:")));
  char **g = C->target == 1 ? cl_insgroups_x86 : C->target == 2 ? cl_insgroups_a64 : C->target == 3 ? cl_insgroups_arm : cl_insgroups_rv;
  if (!sh) cl_fail ("no shared: in", C->shared);
  sec = cl_kid_named (sh, t);
  if (!sec) cl_fail ("no section of", t);
  if (C->target) {
    regs = cl_kid_named (sec, "registers:");
    if (!regs) cl_fail ("no registers in", t);
    while (i < regs->count) {
      char *c = cl_copy (regs->kids[i]->text, regs->kids[i]->len);
      long m, e = 0;
      char **v;
      if (cl_ends (c, ":")) c = cl_no_colon (c);
      v = cl_split_ws (c, &m);
      while (e < m) { cl_set (&C->reserved, v[e]); e++; }
      i++;
    }
  }
  while (q < sec->count) {
    long w = 0;
    struct node *x = sec->kids[q];
    int yes = 0;
    while (g[w]) { if (same (x->text, x->len, g[w])) yes = 1; w++; }
    if (yes) {
      long u = 0;
      while (u < x->count) { char *s = cl_copy (x->kids[u]->text, x->kids[u]->len); cl_reserve_form (s); u++; }
    }
    q++;
  }
  if (C->target == 1) {
    struct cs_buf b;
    char *gnu;
    long at;
    /* x86_64gnu.ff, next to shared.ff */
    cs_b_init (&b);
    at = cstrlen (C->shared);
    while (at > 0 && C->shared[at - 1] != '/') at--;
    cs_b_bytes (&b, (unsigned char *) C->shared, at);
    cs_b_str (&b, "x86_64gnu.ff");
    gnu = cl_copy (b.p, b.n);
    p = cp_file (gnu, &n);
    cl_reserve_gnu (cp_read_ff (p, n));
  }
}
static void cl_begin (void)
{
  T->cl = C;
  T->nodump = 1;
  if (C->began) return;
  C->began = 1;
  C->target = T->target;
  cl_reserve ();
  C->nfieldrec = 0 - 1;
  cl_reserve_target ();
  if (C->indexf) cl_read_index ();
  /* (-J file: the tree's statics, a line each) */
  if (C->staticsf) {
    long n = 0, i = 0;
    unsigned char *p = cp_file (C->staticsf, &n);
    if (!p) cl_fail ("cannot read", C->staticsf);
    while (i < n) {
      long b = i;
      while (i < n && p[i] != '\n') i++;
      if (i > b) cl_set (&C->treestatic, cl_copy (p + b, i - b));
      i++;
    }
  }
}
/* a unit read: its pass */
static void cl_run (void)
{
  struct cl_unit *u = C->units[C->nunits - 1];
  u->t = T;
  u->s = c_state_get ();
  cl_enter (u);
  cl_pass ();
}
/* (the root of a program is laid out where shared.ff's frame has program: ttpc's frame node holds the
   root's children and the frame's others, at most 255; riscv64's frame has 11 more, the others' 10:
   tar's x86_64 root of 246, "too much for frame") */
#define CL_FRAME_ROOM 11
/* (-T) a program's own _start: exit (main ()) */
static void cl_write_start (void)
{
  struct cl_list *sc, *sv;
  if (!C->start) return;
  sc = cl_l ();
  sv = cl_l ();
  cl_push (sc, cl_n ("SYS_exit"));
  cl_push (sc, cl_n ("main"));
  cl_push (sv, cl_n ("void"));
  cl_push (sv, cl_nl ("syscall", sc));
  cl_write_txt (cl_nl ("_start:", sv), 0);
}
/* the license of each file a page is made of, one per file, by the file's name (Header.pm's license_nodes) */
static void cl_license_nodes_of (struct cl_list *units, struct cl_list *o)
{
  struct cl_map h, byi;
  long i = 0, n;
  char **keys;
  h.tab = 0; h.count = 0;
  byi.tab = 0; byi.count = 0;
  while (i < units->n) { struct cl_unit *u = (struct cl_unit *) units->v[i]; cl_put (&byi, u->i, u); i++; }
  keys = cl_keys (&byi, &n);
  i = 0;
  while (i < n) {
    struct cl_header *x;
    cl_enter (cl_get (&byi, keys[i]));
    x = cl_header_of ();
    cl_put_new (&h, x->file, x);
    i++;
  }
  keys = cl_keys (&h, &n);
  i = 0;
  while (i < n) {
    struct cl_header *x = cl_get (&h, keys[i]);
    cl_push (o, cl_n1 ("comment", cl_n (cl_cat3 (x->name, " ", x->file))));
    cl_push (o, cl_license_node (x));
    i++;
  }
}
/* (-K file: the statics of the tree that keep their plain names, reached: a line each, for a program's -J; c2ff.pl's --statics-out) */
static void cl_write_statics (void)
{
  struct cl_map st;
  struct cl_map *maps[2];
  char **keys;
  long fd = cp_create (C->staticsout), m = 0, i = 0, count = 0;
  if (fd < 0) cl_fail ("cannot write", C->staticsout);
  st.tab = 0; st.count = 0;
  maps[0] = &C->fn; maps[1] = &C->var;
  while (m < 2) {
    keys = cl_keys (maps[m], &count);
    i = 0;
    while (i < count) {
      struct cs_decl *d = cl_get (&C->fn, keys[i]);
      long q = 0;
      if (!d) d = cl_get (&C->var, keys[i]);
      while (keys[i][q] && keys[i][q] != ' ') q++;
      if (!keys[i][q] && cl_val (&C->done, keys[i]) && d->sc == SC_STATIC) cl_set (&st, keys[i]);
      i++;
    }
    m++;
  }
  keys = cl_keys (&st, &count);
  i = 0;
  while (i < count) {
    char *n = cl_cat (cl_ffname (keys[i]), "\n");
    cp_write (fd, (unsigned char *) n, cstrlen (n));
    i++;
  }
}
/* every unit read: what the roots reach, its types, the page */
void cl_finish (void)
{
  struct cl_list *all = cl_l ();
  long i = 0, nt, nout;
  /* (every unit read: C++'s overloads' names can be written, Q5) */
  C->vready = 1;
  /* (an object's constructors and destructors are roots) */
  while (i < C->nunits) {
    if (C->units[i]->object) {
      struct cl_list *l = &C->units[i]->ctors;
      long j = 0;
      while (j < l->n) { cl_want ((char *) l->v[j]->text); j++; }
    }
    i++;
  }
  /* (in a program, a function of its own that the tree defines too is a root: glibc's code calls it, as ld takes the
     program's for glibc's references; malloc's tst-interpose defines realloc, which only getdelim calls: left out,
     glibc's realloc took the pointers of the program's malloc) */
  if (C->indexf) {
    long count = 0, j = 0;
    char **keys = cl_keys (&C->fn, &count);
    while (j < count) {
      struct cs_decl *d = cl_get (&C->fn, keys[j]);
      char *f = cl_get (&C->treefile, cl_ffname (keys[j]));
      if (d && d->hasbody && d->sc != SC_STATIC && f && !cl_eq (f, "types.ff")) cl_want (keys[j]);
      j++;
    }
  }
  cl_reach ();
  cl_want_vts ();
  if (C->staticsout) cl_write_statics ();
  /* (an alias of what was left out is left out too: libgcc's __nehf2, of __eqhf2, a function of _Float16) */
  for (;;) {
    long r = 0, w = 0;
    int any = 0;
    struct cl_list *dropped = cl_l ();
    while (r < C->out.n) {
      struct node *x = C->out.v[r];
      if (x->count == 2 && same (x->kids[0]->text, x->kids[0]->len, "alias") && cl_val (&C->left_out, cl_txt (x->kids[1]))) { cl_push (dropped, x); any = 1; }
      else { C->out.v[w] = x; C->outu[w] = C->outu[r]; w++; }
      r++;
    }
    C->out.n = w;
    r = 0;
    while (r < dropped->n) { cl_set (&C->left_out, cl_no_colon (cl_txt (dropped->v[r]))); r++; }
    if (!any) break;
  }
  /* an enum constant whose name a function or a global has too: named with the unit */
  i = 0;
  while (i < C->out.n) {
    char *s = (char *) C->out.v[i]->text;
    if (cl_named_colon (s)) cl_set (&C->enumused, cl_no_colon (s));
    i++;
  }
  cl_types_all ();
  cl_friends_out ();
  nt = C->types.n;
  nout = C->out.n;
  cl_append (all, &C->types);
  cl_append (all, &C->out);
  cl_read_shared ();
  cl_newwords (all);
  /* (the tree's records against the program's in the same words, those of now: after cl_newwords) */
  if (C->program && C->treedefs.count) {
    i = 0;
    C->types.n = 0;
    C->out.n = 0;
    while (i < nt) { cl_push (&C->types, all->v[i]); i++; }
    while (i < nt + nout) { cl_push (&C->out, all->v[i]); i++; }
    cl_tree_types ();
    cl_rc_check ();
    all->n = 0;
    cl_append (all, &C->types);
    cl_append (all, &C->out);
    nt = C->types.n;
  }
  cl_nest_types (all, &nt);
  {
    struct cl_list *ty = cl_slice (all, 0, nt);
    if (C->program && !C->groups) {
      struct cl_header *hx;
      long q = 0;
      cl_enter (C->units[0]);
      hx = cl_header_of ();
      cl_write_txt (cl_license_node (hx), 0);
      cl_write_txt (cl_n1 ("include", cl_n (C->program)), 0);
      while (q < ty->n) { cl_write_txt (ty->v[q], 0); q++; }
      q = 0;
      /* (past the 255 items a node holds, the license, include, types and _start counted, its definitions in
         layers 0: 1: ...: wcsmbs's tst-wcstod-round, 279 wide texts) */
      if (2 + nt + nout + (C->start ? 1 : 0) > 255 - CL_FRAME_ROOM) {
        struct cl_list *outs = cl_slice (all, nt, nt + nout), *y = cl_l ();
        if (nout > 255) cl_layers (outs, y); else cl_push (y, cl_layer_node (0, outs));
        while (q < y->n) { cl_write_txt (y->v[q], 0); q++; }
      } else
        while (q < nout) { cl_write_txt (all->v[nt + q], 0); q++; }
      cl_write_start ();
      out_flush ();
      return;
    }
    /* (-p with -P: a program of many files, sed's: the include, then its groups as a page's) */
    if (C->program) cl_write_txt (cl_n1 ("include", cl_n (C->program)), 0);
    {
      /* (by directory, not by unit: each function's comment names its unit) */
      struct cl_map by, inunits, seen;
      char **order = alloc ((nout + 1) * sizeof (char *));
      long ng = 0, g = 0;
      by.tab = 0; by.count = 0;
      inunits.tab = 0; inunits.count = 0;
      seen.tab = 0; seen.count = 0;
      i = 0;
      while (i < nout) {
        struct cl_unit *u = C->outu[i];
        char *un = cl_unit_name_of (u), *dir;
        struct cl_list *l;
        long d = 0;
        while (un[d] && un[d] != '/') d++;
        dir = cl_copy ((unsigned char *) un, d);
        l = cl_get (&by, dir);
        if (!l) {
          l = cl_l ();
          cl_put (&by, dir, l);
          cl_put (&inunits, dir, cl_l ());
          order[ng] = dir;
          ng++;
        }
        cl_push (l, all->v[nt + i]);
        if (u && !cl_val (&seen, u->i)) {
          cl_set (&seen, u->i);
          cl_push (cl_get (&inunits, dir), (struct node *) u);
        }
        i++;
      }
      /* (a program's types at its top, as a program's of one file: ttpc sees no enum constant of a group's type on the program page) */
      /* (more types than the root holds with the groups beside them, gawk's: in layers of 255, 0: 1:, which every scope sees through) */
      if (C->program && ty->n <= 255 - ng - 3 - CL_FRAME_ROOM) { long q = 0; while (q < ty->n) { cl_write_txt (ty->v[q], 0); q++; } }
      else if (C->program) {
        long q = 0, k = 0;
        while (q < ty->n) {
          long e = q + 255;
          struct cl_list *y = cl_l ();
          if (e > ty->n) e = ty->n;
          cl_layers (cl_slice (ty, q, e), y);
          cl_write_txt (cl_layer_node (k, y), 0);
          k++;
          q = e;
        }
      }
      else cl_write_txt (cl_group (cl_cat (C->page, " types"), ty), 0);
      while (g < ng) {
        struct cl_list *lic = cl_l ();
        cl_license_nodes_of (cl_get (&inunits, order[g]), lic);
        cl_append (lic, cl_get (&by, order[g]));
        cl_write_txt (cl_group (cl_cat3 (C->page, " ", order[g]), lic), 0);
        g++;
      }
    }
  }
  if (C->program) cl_write_start ();
  out_flush ();
}
/* --index: the names the program's tree defines, and the records its types page defines */
static void cl_flat_layers (struct node *n, struct cl_list *o)
{
  long i = 0;
  while (i < n->count) {
    if (cl_is_layer (cl_txt (n->kids[i]))) cl_flat_layers (n->kids[i], o);
    else cl_push (o, n->kids[i]);
    i++;
  }
}
static void cl_read_index (void)
{
  long n, i = 0;
  unsigned char *p = cp_file (C->indexf, &n);
  struct node *root = cl_copy_tree (cp_read_ff (p, n)), *ix = 0;
  struct cl_list *d = cl_l ();
  struct cs_buf b;
  char *tf;
  long at;
  while (i < root->count) { if (cl_is (root->kids[i], "index:")) ix = root->kids[i]; i++; }
  if (!ix) cl_fail ("no index in", C->indexf);
  cl_flat_layers (ix, d);
  i = 0;
  while (i < d->n) {
    char *s = cl_txt (d->v[i]);
    if (cl_ends_colon (s)) s = cl_no_colon (s);
    cl_set (&C->treedefs, s);
    if (d->v[i]->count) cl_put (&C->treefile, s, cl_txt (d->v[i]->kids[0]));
    /* a type of the tree's: a program's string of that text is not written as a text (cl_string_bytes) */
    if (d->v[i]->count && cl_eq (cl_txt (d->v[i]->kids[0]), "types.ff")) cl_set (&C->treetypes, s);
    i++;
  }
  cs_b_init (&b);
  at = cstrlen (C->indexf);
  while (at > 0 && C->indexf[at - 1] != '/') at--;
  cs_b_bytes (&b, (unsigned char *) C->indexf, at);
  cs_b_str (&b, "types.ff");
  tf = cl_copy (b.p, b.n);
  p = cp_file (tf, &n);
  root = cl_copy_tree (cp_read_ff (p, n));
  i = 0;
  while (i < root->count) {
    struct cl_list *y = cl_l ();
    long j = 0;
    cl_flat_layers (root->kids[i], y);
    while (j < y->n) {
      struct node *t = y->v[j];
      struct cl_list *z = cl_l ();
      cl_flat_layers (t, z);
      if (z->n > 1 && (cl_is (z->v[0], "struct") || cl_is (z->v[0], "union")) && cl_ends_colon (cl_txt (t))) { cl_set (&C->treerec, cl_no_colon (cl_txt (t))); cl_put (&C->treerecn, cl_no_colon (cl_txt (t)), t); }
      j++;
    }
    i++;
  }
}
void cl_statics_file (char *f) { C->staticsf = f; }
void cl_asm_names (char **v, long n) { long i = 0; while (i < n) { cl_set (&C->asmname, v[i]); i++; } }
void cl_statics_out (char *f) { C->staticsout = f; }
void cl_tree_more (char *src, char *build, char *name, char *spdx, char *copying)
{
  long i = C->nxt;
  if (i >= 8) { err_str ("csema: more than 8 trees of --tree\n"); cp_exit (2); }
  C->xt_src[i] = src; C->xt_build[i] = build; C->xt_name[i] = name; C->xt_spdx[i] = spdx; C->xt_copying[i] = copying;
  C->nxt = i + 1;
}
void cl_tree (char *name, char *spdx, char *copying, char *build, int groups) { C->tree = name; C->tree_spdx = spdx; C->tree_copying = copying; C->tree_build = build; C->groups = groups; }
void cl_options2 (char *program, char *indexf, int start, char **zero, long nzero, char **weak, long nweak, int keep_going)
{
  long i = 0;
  C->keep_going = keep_going;
  C->program = program;
  C->indexf = indexf;
  C->start = start;
  if (program) { C->ntext = 100000; C->nwide = 100000; }
  while (i < nzero) { cl_set (&C->zero, zero[i]); i++; }
  i = 0;
  while (i < nweak) { cl_set (&C->forceweak, weak[i]); i++; }
}
/* --with FN=NAME: the definition of FN gets with / NAME, so that wherever FN is placed NAME is too (arm's
   libgcc get_eit_entry and glibc's __gnu_Unwind_Find_exidx, which it references only weakly: ld's __exidx_start
   and __exidx_end, the table's bounds gcc's static programs read instead, have no ff form) */
void cl_option_with (char *spec)
{
  long q = 0;
  char *fn, *name;
  struct cl_list *l;
  while (spec[q] && spec[q] != '=') q++;
  if (!spec[q] || !q || !spec[q + 1]) { err_str ("csema: --with FN=NAME\n"); cp_exit (2); }
  fn = cl_copy ((unsigned char *) spec, q);
  name = spec + q + 1;
  l = cl_get (&C->withfn, fn);
  if (!l) { l = cl_l (); cl_put (&C->withfn, fn, l); }
  cl_push (l, cl_n (name));
}
/* the options of csema -l */
void cl_options (char *page, char *glibc_src, char *libgcc_src, char *shared, char **roots, long nroots)
{
  C = alloc (sizeof (struct cl_state));
  C->page = page;
  C->glibc_src = glibc_src;
  C->libgcc_src = libgcc_src;
  C->shared = shared;
  C->roots = roots;
  C->nroots = nroots;
  C->w_ptr = cl_cat ("* ", "pointer");
  C->w_addr = cl_cat ("& ", "address");
  C->w_lref = cl_cat ("& ", "reference");
  C->w_rref = cl_cat ("&& ", "moved");
}
/* (Q23c) the runtime's RTTI roots, after its unit: __dynamic_cast, __csema_dynamic_whole (dynamic_cast<void *>),
   __csema_typeid (typeid through the vptr), and __csema_rtti_keep, which reaches the three class
   type_infos' destructors (so their classes and vtables, which ttpc's type_infos point into); it is never called */
void cl_rtti_roots (void)
{
  char **v = alloc ((C->nroots + 4) * sizeof (char *));
  long i;
  for (i = 0; i < C->nroots; i++) v[i] = C->roots[i];
  v[i++] = "__dynamic_cast";
  v[i++] = "__csema_dynamic_whole";
  v[i++] = "__csema_typeid";
  v[i++] = "__csema_rtti_keep";
  C->roots = v;
  C->nroots = i;
}
/* the last unit's .i by its own path: the --tree tree it is of (cl_unit_build) */
void cl_unit_path (char *path) { if (C->nunits) C->units[C->nunits - 1]->ipath = path; }
/* before a unit is read: its name (the .i, not the copy of it clang read) */
void cl_new_unit (char *name, int object)
{
  struct cl_unit *u = alloc (sizeof (struct cl_unit));
  if (cl_ends (name, ".clang.i")) name = cl_cat (cl_copy ((unsigned char *) name, cstrlen (name) - 8), ".i");
  u->i = name;
  u->object = object;
  if (C->nunits == C->roomunits) {
    long m = C->roomunits * 2 + 64, i = 0;
    struct cl_unit **a = alloc (m * sizeof (struct cl_unit *));
    while (i < C->nunits) { a[i] = C->units[i]; i++; }
    C->units = a;
    C->roomunits = m;
  }
  C->units[C->nunits] = u;
  C->nunits = C->nunits + 1;
  c_state_new ();
}
