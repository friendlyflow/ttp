/* Copyright (C) 2026 Nico Verrijdt
   This file is part of ttp. It is free software: you can redistribute it
   and/or modify it under the terms of the GNU General Public License as
   published by the Free Software Foundation, version 3 of the License.
   It comes with no warranty. See the file LICENSE for the full text.  */

/* cs_l.c (in cs.c): struct and union layout, as clang's Itanium builder
   for the generic (System V) ABI lays them out, in nbits */
static long long cs_up (long long v, long long a) { return a <= 1 ? v : (v + a - 1) / a * a; }
static long long cs_maxl (long long a, long long b) { return a > b ? a : b; }
/* (M2 Q21) 1 where a subobject of the class b is at offset 0 of the class a: a itself, or a base of it there */
static int cs_at0 (struct cs_rec *a, struct cs_rec *b)
{
  struct cs_field *f;
  if (a == b) return 1;
  for (f = a->first; f; f = f->nxt) if (f->isbase && f->off == 0 && cs_at0 (f->t->rec, b)) return 1;
  return 0;
}
/* 1 where the classes a and b have a subobject of one class both at their offset 0 */
static int cs_share0 (struct cs_rec *a, struct cs_rec *b)
{
  struct cs_field *f;
  if (cs_at0 (a, b)) return 1;
  for (f = b->first; f; f = f->nxt) if (f->isbase && f->off == 0 && cs_share0 (a, f->t->rec)) return 1;
  return 0;
}
/* (Q22, batch 3) 1 where the field f of r is a virtual base's */
static int cs_bvirt_f (struct cs_rec *r, struct cs_field *f)
{
  int k;
  for (k = 0; k < r->nbase; k++) if (r->bfld[k] == f) return r->bvirt[k];
  return 0;
}
/* (Q22, batch 3) r's primary base: its base, where that is not virtual, else 0 */
static struct cs_rec *cs_prim (struct cs_rec *r) { return r->base && !r->bvirt[r->pk] ? r->base : 0; }
static void cs_layout (struct cs_rec *r)
{
  struct cs_field *f;
  int un = r->k == TY_UNION;
  long long dsize = 0, sz = 0, unfilled = 0, algn = 8;
  if (r->laid) return;
  r->laid = 1;
  if (!r->complete) { r->bytes = 0; r->isal = 1; return; }
  /* (Q22, batch 3: ttpc's vtable of a class with virtual bases has slots) */
  if (r->nvb && !r->nvirt) cs_fail ("not yet: a class with a virtual base and no virtual function in its own vtable (Q22, batch 3)", 0);
  /* (C++, M2 Q19: a dynamic class's vptr at 0, where its base has none: its fields after it) */
  if (r->dyn && !(cs_prim (r) && cs_prim (r)->dyn)) { dsize = sz = T->pbytes * 8; algn = cs_maxl (algn, T->pbytes * 8); }
  /* (M2 Q22a (a): a primary base that is not first goes at 0 before the others, Itanium's order) */
  if (r->nbase && r->pk) {
    struct cs_field *p = r->bfld[r->pk];
    cs_layout (r->bases[r->pk]);
    p->off = 0;
    dsize = sz = p->bwhole ? cs_ty_size (p->t) * 8 : r->bases[r->pk]->nvsize;
    algn = cs_maxl (algn, r->bases[r->pk]->nvalign);
  }
  f = r->first;
  while (f) {
    struct cs_ty *ft = f->t;
    int packed = r->packed || f->packed;
    long long tsize = cs_ty_size (ft) * 8, talign = cs_ty_align (ft) * 8;
    if (f->width >= 0) {
      long long fsize = f->width, falign = talign, off = un ? 0 : dsize - unfilled;
      if (packed && fsize != 0) falign = 1;
      if (f->algn) falign = cs_maxl (falign, f->algn * 8);
      if (fsize == 0 || ((off & (falign - 1)) + fsize > tsize)) off = cs_up (off, falign);
      else if (f->algn) off = cs_up (off, f->algn * 8);
      f->off = off;
      if (un) dsize = cs_maxl (dsize, cs_up (fsize, 8));
      else { long long ns = off + fsize; dsize = cs_up (ns, 8); unfilled = dsize - ns; }
      sz = cs_maxl (sz, dsize);
      /* (an unnamed one aligns nothing, but of width 0 on AAPCS: the record as its type, unwind-arm-common.h's long long int :0) */
      algn = cs_maxl (algn, f->name || (fsize == 0 && T->target >= 2) ? falign : 8);
    } else if (f->isbase && r->nbase && r->pk && f == r->bfld[r->pk]) {
      /* (laid out above) */
    } else if (f->isbase && cs_bvirt_f (r, f)) {
      /* (Q22, batch 3: a virtual base after the non-virtual part, below) */
    } else if (f->isbase) {
      /* (C++, M2 Q18: the base subobject at 0; the fields after its data size unless it is POD for layout (whole);
         an empty base takes no bytes) */
      struct cs_rec *b = f->t->rec;
      cs_layout (b);
      /* (Q22, batch 3: a base with virtual bases takes its non-virtual part, at its alignment) */
      if (b->nvb) { tsize = b->nvsize; talign = b->nvalign; }
      /* (M2 Q21: a later base at its alignment after the data size so far; an empty one at 0, as Itanium puts it
         where no subobject of one of its classes is at 0 already: else it moves, not yet) */
      /* (batch 3: after the class's own vptr, where its bases have none, as a later base) */
      if (f == r->first && !r->pk && !(r->dyn && !(cs_prim (r) && cs_prim (r)->dyn))) f->off = 0;
      else if (!b->dsize && !f->bwhole) {
        struct cs_field *g;
        f->off = 0;
        for (g = r->first; g != f; g = g->nxt)
          if (g->isbase && g->off == 0 && cs_share0 (g->t->rec, b))
            cs_fail ("not yet: an empty base class where a subobject of its class is at offset 0 already (Itanium moves it)", 0);
      } else f->off = cs_up (dsize, talign);
      dsize = cs_maxl (dsize, f->off + (f->bwhole ? tsize : b->nvsize));
      unfilled = 0;
      sz = cs_maxl (sz, dsize);
      algn = cs_maxl (algn, talign);
    } else {
      long long falign = talign, off;
      unfilled = 0;
      if (packed) falign = 8;
      if (f->algn) falign = cs_maxl (falign, f->algn * 8);
      off = un ? 0 : cs_up (dsize, falign);
      f->off = off;
      if (un) dsize = cs_maxl (dsize, tsize); else dsize = off + tsize;
      sz = cs_maxl (sz, dsize);
      algn = cs_maxl (algn, falign);
    }
    f = f->nxt;
  }
  if (r->algn) algn = cs_maxl (algn, r->algn * 8);
  /* (Q22, batch 3: the non-virtual part's data size and alignment, then each virtual base at its non-virtual part's
     alignment after the data size so far, in their order (cs_vb_of); an empty one at 0) */
  r->nvsize = dsize;
  r->nvalign = algn;
  {
    int i;
    for (i = 0; i < r->nvb; i++) {
      struct cs_rec *v = r->vb[i];
      cs_layout (v);
      if (!v->nvsize) {
        if (cs_share0 (r, v)) cs_fail ("not yet: an empty virtual base class where a subobject of its class is at offset 0 already (Itanium moves it)", 0);
        r->vboff[i] = 0;
      } else {
        r->vboff[i] = cs_up (dsize, v->nvalign);
        dsize = r->vboff[i] + v->nvsize;
      }
      sz = cs_maxl (sz, dsize);
      algn = cs_maxl (algn, v->nvalign);
    }
  }
  r->dsize = dsize;
  r->isal = algn / 8;
  r->bytes = cs_up (sz, algn) / 8;
}
/* the layout as clang's -fdump-record-layouts, as clangsema.pl keeps it */
static void cs_lay_fields (struct cs_rec *r, long long base, int depth)
{
  struct cs_field *f = r->first;
  int vi;
  while (f) {
    long long off = base + f->off;
    long ind = 0;
    /* (Q22, batch 3: a virtual base's subobject once, after the fields of the object's own class: below) */
    if (f->isbase && cs_bvirt_f (r, f)) { f = f->nxt; continue; }
    if (T->tree) while (ind < depth) { cs_b_str (&T->out, "  "); ind++; }
    cs_b_str (&T->out, "at");
    cs_b_byte (&T->out, T->tree ? '\t' : ' ');
    if (f->width >= 0) {
      long long by = off / 8;
      cs_b_ll (&T->out, by);
      cs_b_byte (&T->out, ':');
      if (f->width == 0) cs_b_byte (&T->out, '-');
      else { cs_b_ll (&T->out, off - by * 8); cs_b_byte (&T->out, '-'); cs_b_ll (&T->out, off - by * 8 + f->width - 1); }
    } else cs_b_ll (&T->out, off / 8);
    cs_b_byte (&T->out, T->tree ? '\t' : ' ');
    cs_b_ll (&T->out, depth);
    cs_b_byte (&T->out, T->tree ? '\t' : ' ');
    if (f->name) cs_b_bytes (&T->out, f->name, f->nlen); else cs_b_byte (&T->out, '-');
    cs_b_byte (&T->out, '\n');
    if (f->width < 0 && cs_is_rec (f->t)) cs_lay_fields (cs_canon (f->t)->rec, off / 8 * 8, depth + 1);
    f = f->nxt;
  }
  if (depth != 1) return;
  for (vi = 0; vi < r->nvb; vi++) {
    long ind = 0;
    if (T->tree) while (ind < depth) { cs_b_str (&T->out, "  "); ind++; }
    cs_b_str (&T->out, "at");
    cs_b_byte (&T->out, T->tree ? '\t' : ' ');
    cs_b_ll (&T->out, (base + r->vboff[vi]) / 8);
    cs_b_byte (&T->out, T->tree ? '\t' : ' ');
    cs_b_ll (&T->out, depth);
    cs_b_byte (&T->out, T->tree ? '\t' : ' ');
    cs_b_str (&T->out, "- virtual\n");
    cs_lay_fields (r->vb[vi], base + r->vboff[vi], depth + 1);
  }
}
static void cs_lay_dump (struct cs_rec *r)
{
  cs_layout (r);
  if (!T->dump) return;
  cs_b_str (&T->out, cs_pick (T->tree, "layout\t0\t", "layout 0 "));
  if (!r->tag && r->td) { cs_b_str (&T->out, "td "); cs_b_bytes (&T->out, r->td, r->tdlen); }
  else {
    cs_b_str (&T->out, cs_pick (r->k == TY_STRUCT, "struct ", "union "));
    if (r->tag) cs_b_bytes (&T->out, r->tag, r->tlen); else cs_b_bytes (&T->out, r->loc, r->llen);
  }
  cs_b_byte (&T->out, '\n');
  cs_lay_fields (r, 0, 1);
  cs_b_str (&T->out, cs_pick (T->tree, "  size\t", "size "));
  cs_b_ll (&T->out, r->bytes);
  cs_b_str (&T->out, cs_pick (T->tree, "\talign\t", " align "));
  cs_b_ll (&T->out, r->isal);
  cs_b_byte (&T->out, '\n');
}
