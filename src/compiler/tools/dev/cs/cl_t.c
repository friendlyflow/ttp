/* Copyright (C) 2026 Nico Verrijdt
   This file is part of ttp. It is free software: you can redistribute it
   and/or modify it under the terms of the GNU General Public License as
   published by the Free Software Foundation, version 3 of the License.
   It comes with no warranty. See the file LICENSE for the full text.  */

/* cl_t.c (in cs.c): names and types, as gen/c2ff.pl's ctype and its pass over a unit's declarations */
static char *cl_reserved_words[] = {
  "if", "else", "while", "for", "return", "break", "continue", "comment", "address", "content", "syscall", "U", "L", "UL", "LL", "ULL",
  "array", "struct", "union", "enum", "function", "sizeof", "alignof", "compile", "emit", "fail", "number",
  "target", "include", "workspace", "switch", "case", "default", "goto", "char", "short", "int", "long", "void",
  "type", "i8", "i16", "i32", "i64", "i128", "u8", "u16", "u32", "u64", "u128", "float16", "bfloat16", "fract", "accum", "va_list", "va_start", "va_arg", "va_end", "va_copy",
  "alias", "ifunc", "asm", "items", "cast", "weak", "va_arg_pack", "va_arg_pack_len", "real", "imag", "generic", "section", "constructor", "destructor", "fs", "vector", "line", "byte", "half", "word", "dword",
  /* (the words ttpc takes by their name alone, the shared page's and its own: license a comment to it, as comment (gzip's
     license (), whose call a bare leaf license dropped), the layout's frame, program, origin and elf_header, the data's
     ascii, align, reserve, bss, bits and rel, and with, packed, cleanup and alloca: as an instruction word, 2026-11-26) */
  "license", "frame", "program", "origin", "elf_header", "ascii", "align", "reserve", "bss", "bits", "rel", "with", "packed", "cleanup", "alloca",
  /* (and avx, avx512: a function's mark of AVX code, 2026-12-20) */
  "avx", "avx512", 0
};
static char *cl_reg_words[] = { "zero", "ra", "sp", "gp", "tp", "fp", "pc", 0 };
static char *cl_reg_pre[] = { "x", "a", "s", "t", "f", "fa", "fs", "ft", "v", 0 };
static void cl_reserve (void)
{
  long i = 0;
  while (cl_reserved_words[i]) { cl_set (&C->reserved, cl_reserved_words[i]); i++; }
  /* (riscv64's registers; another target's its own, cl_reserve_target) */
  if (C->target) return;
  i = 0;
  while (cl_reg_words[i]) { cl_set (&C->reserved, cl_reg_words[i]); i++; }
  i = 0;
  while (cl_reg_pre[i]) {
    long j = 0;
    while (j < 32) { cl_set (&C->reserved, cl_cat (cl_reg_pre[i], cl_num (j))); j++; }
    i++;
  }
}
static char *cl_vname_key (char *k);
static char *cl_ffname (char *n)
{
  /* (C++: a function's key, of its parameters, is written as its name, Q5) */
  if (C->vready) { char *v = cl_vname_key (n); if (v) return v; }
  if (!cl_val (&C->reserved, n)) return n;
  return cl_cat (n, "'");
}
static char *cl_dn (struct cs_decl *d)
{
  if (d->mkey) { if (!cl_has (&C->vdecl, d->mkey)) cl_put (&C->vdecl, d->mkey, d); return d->mkey; }
  return cl_copy (d->name, d->nlen);
}
/* (inside an always_inline wrapper, its own name is the external's, as gnu_inline has it: open's calls __open_alias,
   but a wrapper that calls its name calls the tree's) */
/* (cl_x.c's: the one return of a function's body, or cl_inl_body's one value of declarations, ifs and returns
   (inet_pton, wcscpy); an always_inline wrapper of more, fcntl2.h's open (__va_arg_pack_len, __open_too_many_args)
   or error.h's error, is skipped as before: the tree's function is called, which gcc's inlining reaches too where
   the wrapper's checks pass) */
static struct cs_st *cl_only_return (struct cs_decl *d);
static struct cs_ex *cl_inl_body (struct cs_decl *d);
static char *cl_own (char *n) { char *o = cl_get (&C->own, n); if (o && C->cur_fn && cl_eq (C->cur_fn, o) && cl_get (&C->ainlown, o)) return n; if (o) return o; o = cl_get (&C->extown, n); if (o) return o; return n; }
static void cl_want (char *n)
{
  if (cl_val (&C->done, n)) return;
  cl_set (&C->done, n);
  if (C->ntodo == C->roomtodo) {
    long m = C->roomtodo * 2 + 64, i = 0;
    struct node **a = alloc (m * sizeof (struct node *));
    while (i < C->ntodo) { a[i] = C->todo[i]; i++; }
    C->todo = a;
    C->roomtodo = m;
  }
  C->todo[C->ntodo] = (struct node *) n;
  C->ntodo = C->ntodo + 1;
}
/* (C++: a method wanted, by its key; its declaration noted: a method no unit defines stops, cl_m.c) */
static void cl_want_m (struct cs_decl *m)
{
  if (!m->mkey) return;
  cl_put_new (&C->mwant, m->mkey, m);
  cl_want (m->mkey);
}
static void cl_local_name (unsigned char *p, long n) { if (p && n) cl_set (&C->localname, cl_copy (p, n)); }
/* ---- records and enums ---- */
static char *cl_rec_kind (struct cs_rec *r)
{
  if (r->k == TY_ENUM) return "enum";
  if (r->k == TY_UNION) return "union";
  return "struct";
}
/* what clang's anon_key finds: base:line:col of the record's place */
static char *cl_anon_key (struct cs_rec *r)
{
  char *s = cl_copy (r->loc, r->llen);
  long i = 9, base = 9, n = cstrlen (s);
  while (s[i]) { if (s[i] == '/') base = i + 1; i++; }
  s[n - 1] = 0;
  return s + base;
}
/* the anonymous record a type's spelling shows, under its pointers and arrays */
static struct cs_rec *cl_anon_in (struct cs_ty *t)
{
  while (t) {
    if (t->k == TY_PTR || t->k == TY_ARRAY) { t = t->to; continue; }
    if (t->k == TY_STRUCT || t->k == TY_UNION || t->k == TY_ENUM) { if (!t->rec->tag && !t->rec->td) return t->rec; return 0; }
    return 0;
  }
  return 0;
}
static void cl_anon_fields (struct cs_rec *r, char *rname);
static int cl_same_def (struct cs_rec *a, struct cs_rec *b);
static int cl_enum_more (struct cs_rec *o, struct cs_rec *d);
static void cl_set_enumd (char *tag, struct cs_rec *d)
{
  struct cs_rec *o = cl_get (&C->enumd, tag);
  if (!o || (!o->nenums && d->nenums) || cl_enum_more (o, d)) cl_put (&C->enumd, tag, d);
}
/* (another unit's with every constant of the first, of the same value, and more: gcc's dwarf2.h's over glibc's) */
static int cl_enum_more (struct cs_rec *o, struct cs_rec *d)
{
  long i = 0, j;
  long long v = 0 - 1;
  if (d->nenums <= o->nenums) return 0;
  while (i < o->nenums) {
    int found = 0;
    long long ov = o->enums[i]->val;
    j = 0;
    while (j < d->nenums) {
      if (same (d->enums[j]->name, d->enums[j]->nlen, cl_copy (o->enums[i]->name, o->enums[i]->nlen))) { if (d->enums[j]->val == ov) found = 1; break; }
      j++;
    }
    if (!found) return 0;
    i++;
  }
  (void) v;
  return 1;
}
static char *cl_rname (struct cs_rec *r) { if (r->tag) return cl_copy (r->tag, r->tlen); if (r->td) return cl_copy (r->td, r->tdlen); return 0; }
/* (two enums of the same constants, of the same values) */
static int cl_same_enum (struct cs_rec *a, struct cs_rec *b)
{
  long i = 0;
  if (a == b) return 1;
  if (a->nenums != b->nenums) return 0;
  while (i < a->nenums) {
    if (a->enums[i]->val != b->enums[i]->val || a->enums[i]->nlen != b->enums[i]->nlen) return 0;
    if (!same (a->enums[i]->name, a->enums[i]->nlen, cl_copy (b->enums[i]->name, b->enums[i]->nlen))) return 0;
    i++;
  }
  return 1;
}
static void cl_index_enum (struct cs_rec *d);
static char *cl_unit_name (void);
static void cl_anon_fields (struct cs_rec *r, char *rname)
{
  struct cs_inner *i = r->in_first;
  struct cs_rec *last = 0;
  while (i) {
    if (i->r) {
      struct cs_rec *k = i->r;
      last = k;
      if (k->tag) {
        char *nm = cl_copy (k->tag, k->tlen);
        /* (a program's tagged enum declared in a record's field is indexed as one at the top: its constants
           named with its unit where another unit has one of them of another value; xz's lzma2_decoder.c
           enum sequence { ..., SEQ_COPY } (7) beside lzma_decoder.c's field enum's SEQ_COPY (22): lzma_decode
           stored 7, every resume in a match corrupt) */
        if (k->k == TY_ENUM && C->cu && C->treedefs.count) cl_index_enum (k);
        else if (k->k == TY_ENUM) cl_set_enumd (cl_cat ("enum ", nm), k);
        else { cl_put_new (&C->rec, cl_cat3 (cl_rec_kind (k), " ", nm), k); cl_anon_fields (k, nm); }
      }
    } else if (i->f->anon && last && !last->tag && last->k != TY_ENUM) {
      /* (C11's anonymous member, named for its place: of the record it is in where the first at the place differs) */
      struct cs_rec *in = cl_anon_in (i->f->t);
      if (in) {
        char *key = cl_anon_key (in), *atag = cl_get (&C->anon_tag, key);
        struct cs_rec *first = atag ? cl_get (&C->rec, atag) : 0;
        if (first && first != last && !cl_same_def (last, first)) {
          char *name = cl_cat (rname, " anon"), *tag = cl_cat3 (cl_rec_kind (last), " ", name);
          cl_put (&C->anonin, cl_cat3 (cl_cat3 (cl_rec_kind (r), " ", rname), "|", key), tag);
          if (C->cu) cl_put_new (&C->recunit, tag, C->cu);
          cl_put_new (&C->rec, tag, last);
          cl_anon_fields (last, name);
        }
        last = 0;
      }
    } else if (i->f->name && i->f->nlen && last && !last->tag) {
      struct cs_rec *in = cl_anon_in (i->f->t);
      if (in) {
        char *key = cl_anon_key (in), *kind = cl_rec_kind (last);
        char *name = cl_cat3 (rname, " ", cl_copy (i->f->name, i->f->nlen));
        /* (the same place defined otherwise, a skeleton included for another type: by the record it is in) */
        /* (a program's, of a name its tree has: its own, name prog, as its record's (cl_tree_types takes the tree's
           where the same): fts.h's FTS fts_cycle, whose state is a cycle_check_state struct prog of no fields, was
           arm's tree's FTS fts_cycle too, and fts.c's leave_dir read chdir_counter in it: io's tst-fts on arm) */
        if (C->program && C->treedefs.count && cl_val (&C->treedefs, cl_ffname (name))) name = cl_cat (name, " prog");
        /* (a name another unit's record of other fields has already, at another place: this unit's own, named with
           it, as its typedef's (csround9's own __mbstate_t of c.c beside stdio.h's of a.c: its __value was a.c's)) */
        if (C->cu && last->k != TY_ENUM) {
          struct cs_rec *o2 = cl_get (&C->rec, cl_cat3 (cl_rec_kind (last), " ", name));
          if (o2 && o2 != last && !cl_same_def (last, o2)) name = cl_cat3 (name, " ", cl_unit_name ());
        }
        char *atag = cl_get (&C->anon_tag, key);
        struct cs_rec *first = atag ? cl_get (&C->rec, atag) : 0;
        /* (an anonymous enum of a field, another unit's of that name otherwise (liblzma's stream coders, each its
           own typedef struct { enum { SEQ_STREAM_HEADER, ... } sequence; ... } lzma_stream_coder, of other
           constants and values): this unit's, named with it, its constants too where another unit has them of
           other values (index_enum); each constant of the enum is that enum's, as a typedef's enum's) */
        if (last->k == TY_ENUM && C->cu) {
          struct cs_rec *oe = cl_get (&C->enumd, cl_cat ("enum ", name));
          long q = 0;
          if (oe && oe != last && !cl_same_enum (oe, last)) name = cl_cat3 (name, " ", cl_unit_name ());
          cl_index_enum (last);
          while (q < last->nenums) { cl_put (&C->enumof, cl_dn (last->enums[q]), cl_cat ("enum ", name)); q++; }
        }
        if (last->k != TY_ENUM && first && first != last && !cl_same_def (last, first))
          cl_put (&C->anonin, cl_cat3 (cl_cat3 (cl_rec_kind (r), " ", rname), "|", key), cl_cat3 (kind, " ", name));
        else {
          cl_put (&C->anon_tag, key, cl_cat3 (kind, " ", name));
          cl_put (&C->anon_name, key, name);
        }
        if (last->k != TY_ENUM && C->cu) cl_put_new (&C->recunit, cl_cat3 (kind, " ", name), C->cu);
        if (last->k == TY_ENUM) cl_put_new (&C->enumd, cl_cat ("enum ", name), last);
        else { cl_put_new (&C->rec, cl_cat3 (kind, " ", name), last); cl_anon_fields (last, name); }
        last = 0;
      }
    }
    i = i->nxt;
  }
}
static char *cl_unit_name (void);
static void cl_index_enum (struct cs_rec *d)
{
  char *tag = 0;
  long i = 0;
  long long v = -1;
  /* an enum constant another unit has of another value: an anonymous enum's constants are then named
     with this unit (vfprintf-internal.c's local enum { buf_length = 256 / sizeof (CHAR_T) }: 256 in
     the narrow unit, 64 in the wide one, which took 256); a named enum's is only said (left as it was) */
  /* (this unit's own named enum, met again: its own tag, its constants already named) */
  if (d->tag && C->cu && cl_get (&C->ownrec, cl_cat ("enum ", cl_copy (d->tag, d->tlen)))) {
    tag = cl_get (&C->ownrec, cl_cat ("enum ", cl_copy (d->tag, d->tlen)));
    i = d->nenums;
  } else {
    /* (a named enum of a program that another unit of it has with other constants, each of them of no other
       value than another unit's: OpenSSL's apps, each with its own enum OPTION_choice { OPT_COMMON, OPT_V ... },
       ciphers.c's OPT_V a name asn1parse.c's has not: this unit's own too, as one of a constant of another value;
       not one that has every constant of the other's and more, or fewer: cl_enum_more's) */
    struct cs_rec *oe = d->tag && C->cu && C->treedefs.count ? cl_get (&C->progenum, cl_cat ("enum ", cl_copy (d->tag, d->tlen))) : 0;
    if (oe && oe != d && !cl_same_enum (oe, d) && !cl_enum_more (oe, d) && !cl_enum_more (d, oe)) i = 0;
    else
    while (i < d->nenums) {
      char *c = cl_dn (d->enums[i]);
      if (cl_has (&C->enumval, c) && cl_find (&C->enumval, c)->num != d->enums[i]->val) break;
      i++;
    }
  }
  if (tag) ;
  /* (a typedef's anonymous enum too: liblzma's stream_encoder_mt.c and stream_decoder_mt.c each have
     typedef enum { THR_IDLE, ... THR_EXIT } worker_state, of other values; coreutils' gnulib regex's
     re_token_type against glibc's) */
  else if (i < d->nenums && !d->tag && C->cu) {
    long j = 0;
    err_str ("csema: an enum constant of another value than another unit's, named with its unit: ");
    err_str (cl_dn (d->enums[i]));
    err_str (" in ");
    err_str (cl_unit_name ());
    err_str ("\n");
    while (j < d->nenums) {
      char *nn = cl_cat3 (cl_dn (d->enums[j]), " ", cl_unit_name ());
      d->enums[j]->name = (unsigned char *) nn;
      d->enums[j]->nlen = cstrlen (nn);
      j++;
    }
  } else if (i < d->nenums && d->tag && C->cu && C->treedefs.count) {
    /* (a named enum another unit has otherwise, in a program: this unit's own, its constants and its tag
       named with the unit: coreutils' one program has copy.h's enum Dereference_symlink, DEREF_UNDEFINED = 1,
       and ls.c's, = 0 and one more, DEREF_COMMAND_LINE_SYMLINK_TO_DIR, which was in no tree) */
    long j = 0;
    char *key = cl_cat ("enum ", cl_copy (d->tag, d->tlen)), *ownk = cl_cat3 (key, " ", cl_unit_name ());
    err_str ("csema: a named enum another unit has otherwise, its constants and tag named with its unit: ");
    err_str (key);
    err_str (" in ");
    err_str (cl_unit_name ());
    err_str ("\n");
    while (j < d->nenums) {
      char *nn = cl_cat3 (cl_dn (d->enums[j]), " ", cl_unit_name ());
      d->enums[j]->name = (unsigned char *) nn;
      d->enums[j]->nlen = cstrlen (nn);
      j++;
    }
    cl_put (&C->ownrec, key, ownk);
    tag = ownk;
  } else if (i < d->nenums) {
    err_str ("csema: an enum constant of another value than another unit's, not renamed: ");
    err_str (cl_dn (d->enums[i]));
    err_str (" in ");
    err_str (cl_unit_name ());
    err_str ("\n");
  }
  i = 0;
  if (tag) ;
  else if (d->tag) tag = cl_cat ("enum ", cl_copy (d->tag, d->tlen));
  else if (d->nenums) tag = cl_cat3 ("enum ", cl_dn (d->enums[0]), " enum");
  if (!tag) return;
  if (d->tag && C->cu && C->treedefs.count && cl_eq (tag, cl_cat ("enum ", cl_copy (d->tag, d->tlen)))) cl_put_new (&C->progenum, tag, d);
  cl_set_enumd (tag, d);
  if (!d->tag && d->nenums) cl_put_new (&C->tagname, tag, cl_cat (cl_dn (d->enums[0]), " enum"));
  while (i < d->nenums) {
    char *c = cl_dn (d->enums[i]);
    cl_put_new (&C->enumof, c, tag);
    v = d->enums[i]->val;
    if (!cl_has (&C->enumval, c)) cl_make (&C->enumval, c)->num = v;
    i++;
  }
}
static char *cl_unit_name (void);
static char *cl_unit_name_of (struct cl_unit *u);
static int cl_is_fieldname (char *n)
{
  if (C->nfieldrec != C->rec.count) {
    long i = 0;
    C->fieldname.tab = 0;
    C->fieldname.count = 0;
    if (C->rec.tab) while (i < CL_BUCKETS) {
      struct cl_ent *e = C->rec.tab[i];
      while (e) {
        struct cs_field *f = ((struct cs_rec *) e->val)->first;
        while (f) { if (f->name && f->nlen) cl_set (&C->fieldname, cl_ffname (cl_copy (f->name, f->nlen))); f = f->nxt; }
        e = e->nxt;
      }
      i++;
    }
    C->nfieldrec = C->rec.count;
  }
  return cl_val (&C->fieldname, n);
}
static void cl_ctype (struct cs_ty *t, struct cl_list *o);
/* (Q14) an enum of char's or u8's type (char, unsigned char, bool): ttpc reads a leaf after a pointer to it as text, as
   after char / * pointer, so cl_textj knows its name */
static void cl_note_textenum (struct cs_rec *r, char *f)
{
  int k;
  if (r->k != TY_ENUM || !r->fixed) return;
  k = cs_canon (r->fixed)->k;
  if (k == TY_CHAR || k == TY_UCHAR || k == TY_BOOL) cl_set (&C->textenum, f);
}
/* the words of a pointer's type (cl_join's) after which ttpc reads a leaf as text */
static int cl_textj (char *j)
{
  if (cl_eq (j, "address char") || cl_eq (j, "address u8")) return 1;
  return cl_starts (j, "address ") && cl_val (&C->textenum, j + 8);
}
/* a record's or an enum's ff name; it comes with the output */
static char *cl_tag (struct cs_rec *r)
{
  char *nm = cl_rname (r);
  if (nm) {
    char *kind = cl_rec_kind (r), *key = cl_cat3 (kind, " ", nm), *f;
    /* (C++, Q23: the second class of its name in its function, by its address: its own tag, L' f 2) */
    { char *nk = C->recnth.count ? cl_get (&C->recnth, cl_num ((long long) (long) r)) : 0; if (nk) { cl_set (&C->wanttag, nk); return cl_get (&C->tagname, nk); } }
    /* (a function's own definition of the tag) */
    if (C->cur_fn) {
      char *ownk = cl_get (&C->ownfn, cl_cat3 (C->cur_fn, "\t", key));
      if (ownk) {
        cl_set (&C->wanttag, ownk);
        f = cl_get (&C->tagname, ownk);
        if (f) return f;
        f = cl_cat3 (cl_ffname (nm), " ", cl_ffname (C->cur_fn));
        cl_put (&C->tagname, ownk, f);
        cl_note_textenum (r, f);
        return f;
      }
    }
    /* (a unit's own definition of the tag, reg_rec; not the typedef's record whose name the own tag has) */
    if (C->cu) {
      char *ownk = cl_get (&C->ownrec, key);
      if (ownk && !r->tag) { struct cs_rec *ow = cl_get (&C->rec, ownk); if (ow && ow->tag) ownk = 0; }
      if (ownk) {
        cl_set (&C->wanttag, ownk);
        f = cl_get (&C->tagname, ownk);
        if (f) return f;
        f = cl_cat3 (cl_ffname (nm), " ", cl_unit_name ());
        cl_put (&C->tagname, ownk, f);
        cl_note_textenum (r, f);
        return f;
      }
    }
    cl_set (&C->wanttag, key);
    /* (C++, Q16: a nested type's class is written too: it goes under it) */
    if (r->outer) cl_tag (r->outer);
    f = cl_get (&C->tagname, key);
    if (f) return f;
    if (cl_has (&C->var, nm) || cl_has (&C->fn, nm) || cl_has (&C->alias, nm) || cl_has (&C->enumval, nm) || cl_val (&C->localname, nm) || cl_is_fieldname (cl_ffname (nm)) || cl_val (&C->treedefs, cl_ffname (nm)) || cl_val (&C->asmname, nm)) {
      f = cl_cat3 (nm, " ", kind);
      if (C->treedefs.count) f = cl_cat (f, " prog");
    }
    else f = cl_ffname (nm);
    cl_put (&C->tagname, key, f);
    cl_note_textenum (r, f);
    return f;
  }
  {
    char *key = cl_anon_key (r), *tag = cl_get (&C->anon_tag, key), *ownk = 0;
    /* (a unit's own anonymous record, where another unit's at the same place differs) */
    if (C->cu) { ownk = cl_get (&C->ownanon, key); if (ownk) tag = ownk; }
    /* (a record's own, first) */
    if (C->cur_tag) { char *in = cl_get (&C->anonin, cl_cat3 (C->cur_tag, "|", key)); if (in) { ownk = in; tag = in; } }
    if (tag) {
      char *f = cl_get (&C->tagname, tag);
      cl_set (&C->wanttag, tag);
      if (f) return f;
      /* (the tag less its kind) */
      if (ownk) { long b = 0; while (ownk[b] != ' ') b++; f = ownk + b + 1; }
      else f = cl_get (&C->anon_name, key);
      cl_put (&C->tagname, tag, f);
      return f;
    }
    /* (an anonymous enum: its underlying type where the source writes one (Q14), else int) */
    if (r->k == TY_ENUM && r->fixed) { struct cl_list *w = cl_l (); cl_ctype (r->fixed, w); return (char *) w->v[0]->text; }
    if (r->k == TY_ENUM) return "int";
    cl_fail ("no ff type for an anonymous record at", key);
  }
  return 0;
}
/* ---- types ---- */
static void cl_w (struct cl_list *o, char *s) { cl_push (o, cl_n (s)); }
static void cl_ctype (struct cs_ty *t, struct cl_list *o);
/* a spelling without its qualifiers and attributes, its spaces single: what ctype makes of one before it looks at it */
static char *cl_key_norm (char *s, int raw)
{
  struct cs_buf b;
  long i = 0;
  cs_b_init (&b);
  while (s[i]) {
    int word_start = i == 0 || !(cl_alpha (s[i - 1]) || cl_digit (s[i - 1]));
    if (word_start && (cl_starts (s + i, "const") || cl_starts (s + i, "volatile") || cl_starts (s + i, "restrict") || cl_starts (s + i, "__restrict"))) {
      long e = i;
      while (cl_alpha (s[e]) || cl_digit (s[e])) e++;
      if (e - i == 5 || e - i == 8 || e - i == 10) {
        char *w = cl_copy ((unsigned char *) s + i, e - i);
        if (cl_eq (w, "const") || cl_eq (w, "volatile") || cl_eq (w, "restrict") || cl_eq (w, "__restrict")) { i = e; continue; }
      }
    }
    if (word_start && cl_starts (s + i, "__attribute__") && !cl_starts (s + i, "__attribute__((__vector_size__") && !cl_starts (s + i, "__attribute__((address_space")) {
      long e = i + 13, d = 0;
      while (s[e]) { if (s[e] == '(') d++; if (s[e] == ')') { d--; if (d == 0) { e++; break; } } e++; }
      i = e;
      continue;
    }
    cs_b_byte (&b, s[i]);
    i++;
  }
  s = cl_copy (b.p, b.n);
  cs_b_init (&b);
  i = 0;
  while (s[i]) {
    /* (raw: a function type through a typedef's name, by expand, which leaves the spaces of a const it takes out: __ssize_t (void *,  char *, size_t) is not __ssize_t (void *, char *, size_t), cookie_write_function_t and cookie_read_function_t) */
    if (s[i] == ' ' && raw) {
      long e = i;
      while (s[e] == ' ') e++;
      if (!b.n || !s[e]) { i = e; continue; }
    }
    else if (s[i] == ' ') { while (s[i] == ' ') i++; if (b.n && s[i]) cs_b_byte (&b, ' '); continue; }
    cs_b_byte (&b, s[i]);
    i++;
  }
  /* (its parameters trimmed: the last balanced ( ) at the end) */
  s = cl_copy (b.p, b.n);
  i = b.n - 1;
  if (i > 0 && s[i] == ')') {
    long d = 0;
    while (i >= 0) {
      if (s[i] == ')') d++;
      if (s[i] == '(') { d--; if (!d) break; }
      i--;
    }
    if (i >= 0 && s[i + 1] == ' ') {
      long j = i + 1;
      while (s[j + 1]) { s[j] = s[j + 1]; j++; }
      s[j] = 0;
    }
  }
  return s;
}
/* a pointer to a function: its type's name, made once per spelling */
static char *cl_fntype (struct cs_ty *f, int raw)
{
  struct cs_buf b, in;
  char *key, *name;
  cs_b_init (&b);
  cs_b_init (&in);
  cs_p_type (&b, f, &in, 1);
  key = cl_key_norm (cl_copy (b.p, b.n), raw);
  /* (arm's pcs ("aapcs") of the function type: a type of its own, base pcs first) */
  if (f->pcs) key = cl_cat (key, " pcs");
  name = cl_get (&C->fntype, key);
  if (name) return name;
  C->fnlast = C->fnlast + 1;
  /* (with --index, not a name of the tree's own) */
  while (cl_val (&C->treedefs, cl_cat ("fn", cl_num (C->fnlast)))) C->fnlast = C->fnlast + 1;
  name = cl_cat ("fn", cl_num (C->fnlast));
  cl_put (&C->fntype, key, name);
  if (C->nfnt == C->roomfnt) {
    long m = C->roomfnt * 2 + 32, i = 0;
    char **a = alloc (m * sizeof (char *));
    struct cs_ty **x = alloc (m * sizeof (struct cs_ty *));
    while (i < C->nfnt) { a[i] = C->fnt_name[i]; x[i] = C->fnt_ty[i]; i++; }
    C->fnt_name = a;
    C->fnt_ty = x;
    C->roomfnt = m;
  }
  C->fnt_name[C->nfnt] = name;
  C->fnt_ty[C->nfnt] = f;
  C->nfnt = C->nfnt + 1;
  return name;
}
/* an array's count that is a const integer global of the unit: its number (c2ff's constcounts) */
static int cl_vla_const (struct cs_ty *c, long long *v)
{
  struct node *k = c->count;
  struct cl_ent *e;
  if (!k || k->count || !cl_alpha (k->text[0])) return 0;
  e = cl_find (&C->constint, nd_cstr (k));
  if (!e) return 0;
  *v = e->num;
  return 1;
}
static int cl_is_va_rec (struct cs_ty *c, char *tag) { return (c->k == TY_STRUCT) && c->rec->tag && same (c->rec->tag, c->rec->tlen, tag); }
/* a type under its typedef names as c2ff.pl's ctype reads them: the unit's own
   typedef of the name, else the one all units share (the first that is not
   void: _IO_lock_t outside and inside libio's lock) */
static struct cs_ty *cl_td_walk (struct cs_ty *t)
{
  while (cs_sugar (t)) {
    if (t->k == TY_TYPEDEF && t->name) {
      char *nm = cl_copy (t->name, t->nlen);
      struct cs_ty *g = 0;
      if (C->cu) g = cl_get (&C->owntd, nm);
      if (!g) g = cl_get (&C->typedef_t, nm);
      if (g) { t = g; continue; }
    }
    t = t->to;
  }
  return t;
}
/* fixed point's words (the user's), by its code */
static char *cl_fix_words[] = {
  "short fract", "fract", "long fract", "short accum", "accum", "long accum",
  "unsigned short fract", "unsigned fract", "unsigned long fract", "unsigned short accum", "unsigned accum", "unsigned long accum",
  "sat short fract", "sat fract", "sat long fract", "sat short accum", "sat accum", "sat long accum",
  "sat unsigned short fract", "sat unsigned fract", "sat unsigned long fract", "sat unsigned short accum", "sat unsigned accum", "sat unsigned long accum", 0
};
static void cl_ctype (struct cs_ty *t, struct cl_list *o)
{
  int q = cs_quals (t);
  struct cs_ty *c = cs_canon (cl_td_walk (t));
  if (q & Q_FS) { if (c->k != TY_ARRAY) cl_w (o, "fs"); }
  while (c->k == TY_ATOMIC) c = cs_canon (c->to);
  if (cs_k_fix (c->k)) { cl_w (o, cl_fix_words[c->k - TY_FX0]); return; }
  switch (c->k) {
  case TY_VOID: cl_w (o, "void"); return;
  case TY_BOOL: cl_w (o, "u8"); return;
  case TY_CHAR: cl_w (o, "char"); return;
  case TY_SCHAR: cl_w (o, "i8"); return;
  case TY_UCHAR: cl_w (o, "u8"); return;
  case TY_SHORT: cl_w (o, "short"); return;
  case TY_USHORT: cl_w (o, "u16"); return;
  case TY_INT: cl_w (o, "int"); return;
  case TY_UINT: cl_w (o, "u32"); return;
  case TY_LONG: cl_w (o, "long"); return;
  case TY_ULONG: if (C->target == 3) cl_w (o, "u32"); else cl_w (o, "u64"); return;
  case TY_LLONG: cl_w (o, "i64"); return;
  case TY_ULLONG: cl_w (o, "u64"); return;
  case TY_FLOAT: cl_w (o, "float"); return;
  case TY_DOUBLE: cl_w (o, "double"); return;
  case TY_LDOUBLE: cl_w (o, "long double"); return;
  case TY_FLOAT128: if (C->target == 1) cl_w (o, "float128"); else cl_w (o, "long double"); return;
  case TY_FLOAT16: case TY_HALF: cl_w (o, "float16"); return;
  case TY_BF16: cl_w (o, "bfloat16"); return;
  case TY_INT128: cl_w (o, "i128"); return;
  case TY_UINT128: cl_w (o, "u128"); return;
  case TY_COMPLEX: {
    int k = cs_kind (c->to);
    if (k == TY_FLOAT) cl_w (o, "complex float");
    else if (k == TY_DOUBLE) cl_w (o, "complex double");
    else if (k == TY_LDOUBLE) cl_w (o, "complex long double");
    else if (k == TY_FLOAT16) cl_w (o, "complex float16");
    else if (k == TY_FLOAT128) cl_w (o, "complex float128");
    else cl_fail ("no ff type for a complex of that type", 0);
    return;
  }
  case TY_PTR: {
    struct cs_ty *to = cs_canon (c->to);
    if (C->target == 1 && cl_is_va_rec (to, "__va_list_tag")) { cl_w (o, "va_list"); return; }
    /* (C++: a reference, its word before the type in the words of before, after it now: int / & reference) */
    if (c->ref) { cl_w (o, c->ref == 1 ? C->w_lref : C->w_rref); cl_ctype (c->to, o); return; }
    cl_w (o, "address");
    if (to->k == TY_FUNC) { cl_w (o, cl_fntype (to, c->to->k == TY_TYPEDEF)); return; }
    cl_ctype (c->to, o);
    return;
  }
  case TY_ARRAY:
    if (C->target == 1 && cl_is_va_rec (cs_canon (c->to), "__va_list_tag") && c->n == 1) { cl_w (o, "va_list"); return; }
    cl_w (o, "array");
    cl_ctype (c->to, o);
    if (c->n == -2) {
      long long cv;
      if (!cl_vla_const (c, &cv)) cl_fail ("no ff type for a variable-length array here", 0);
      cl_w (o, cl_num (cv));
    }
    else if (c->n < 0) cl_w (o, "[]");
    else cl_w (o, cl_num (c->n));
    return;
  case TY_VECTOR:
    cl_w (o, "vector");
    cl_ctype (c->to, o);
    cl_w (o, cl_num (c->n / cs_ty_size (c->to)));
    return;
  case TY_STRUCT: case TY_UNION: case TY_ENUM:
    if (c->k == TY_STRUCT && C->target >= 2 && cl_is_va_rec (c, "__va_list")) { cl_w (o, "va_list"); return; }
    cl_w (o, cl_tag (c->rec));
    return;
  }
  cl_fail ("no ff type for a type of kind", cl_num (c->k));
}
static struct cl_list *cl_ct (struct cs_ty *t) { struct cl_list *l = cl_l (); cl_ctype (t, l); return l; }
/* the bytes of a scalar or an address: what the atomics need (c2ff's %wsize) */
static long cl_wsize (char *w)
{
  if (cl_eq (w, "char") || cl_eq (w, "i8") || cl_eq (w, "u8")) return 1;
  if (cl_eq (w, "short") || cl_eq (w, "i16") || cl_eq (w, "u16")) return 2;
  if (cl_eq (w, "int") || cl_eq (w, "i32") || cl_eq (w, "u32")) return 4;
  if (cl_eq (w, "long") || cl_eq (w, "i64") || cl_eq (w, "u64") || cl_eq (w, "address")) return 8;
  return 0;
}
/* csize: 0 where it has none */
static long cl_csize (struct cs_ty *t)
{
  struct cl_list *l;
  if (cs_kind (t) == TY_ENUM && cs_kind (t) == TY_ENUM) { return 4; }
  l = cl_ct (t);
  if (C->target == 3 && (cl_eq ((char *) l->v[0]->text, "long") || cl_eq ((char *) l->v[0]->text, "address"))) return 4;
  return cl_wsize ((char *) l->v[0]->text);
}
/* the C name a floating type has, as c2ff's tword: "" for none */
static char *cl_tword_t (struct cs_ty *t)
{
  int k = cs_kind (t);
  if (k == TY_FLOAT) return "float";
  if (k == TY_DOUBLE) return "double";
  if (k == TY_LDOUBLE) return "long double";
  if (k == TY_FLOAT128) return "float128";
  return "";
}
static char *cl_q128 (void) { if (C->target == 1) return "float128"; return "long double"; }
/* ---- the unit's declarations ---- */
static void cl_ps_names (struct cs_decl *d)
{
  long i = 0;
  if (d->thisd) cl_local_name (d->thisd->name, d->thisd->nlen);
  while (i < d->np) { cl_local_name (d->ps[i].name, d->ps[i].nlen); i++; }
}
/* a section's name is written as C has it, one leaf, dots too (the user's choice "b", 2026-12-15: .init_array,
   .data.rel.ro); one of a blank, a control byte, an escape or a quote (the name as the source spells it: glibc's
   link_warning, ".gnu.warning.gets" "\n\t#", where gcc's assembler takes the rest for a comment), or past a
   leaf's 255 bytes, is dropped */
static int cl_section_name_ok (char *s)
{
  long i = 0;
  if (!s[0]) return 0;
  while (s[i]) { if (s[i] <= ' ' || s[i] == 127 || s[i] == '\\' || s[i] == '"' || i >= 255) return 0; i++; }
  return 1;
}
/* (a global of .preinit_array, .init_array or .fini_array: run by the start code or at exit, as a constructor is) */
static int cl_section_runs (char *s)
{
  return cl_eq (s, ".preinit_array") || cl_eq (s, ".init_array") || cl_eq (s, ".fini_array");
}
/* asm ("memset = __memset_generic") at the top of a unit: its calls of memset are of __memset_generic */
/* a top-level asm's lines ".globl N" and ".set N, V" or "N = V", V a number: an absolute symbol the unit defines
   (localeinfo.h's _NL_CURRENT_DEFINE_ABS: lc-ctype.c's _nl_current_LC_CTYPE_used, whose address setlocale tests);
   N is then defined in this unit, a char of value V: its address not 0, as the linker's would be */
static char *cl_asm_word (char *s, long *at)
{
  long b, e;
  while (s[*at] == ' ' || s[*at] == '\t') (*at)++;
  b = *at;
  while (cl_alpha (s[*at]) || cl_digit (s[*at]) || s[*at] == '_' || s[*at] == '.' || s[*at] == '$') (*at)++;
  e = *at;
  return cl_copy ((unsigned char *) s + b, e - b);
}
static void cl_asm_absdefs (char *s)
{
  struct cl_map globl;
  long at = 0;
  globl.tab = 0; globl.count = 0;
  while (s[at]) {
    long e = at, p = at;
    char *w, *nm = 0, *v = 0;
    /* (the asm's text as written: its \\n two bytes) */
    while (s[e] && s[e] != '\n' && s[e] != ';' && !(s[e] == '\\' && s[e + 1] == 'n')) e++;
    w = cl_asm_word (s, &p);
    if (cl_eq (w, ".globl") || cl_eq (w, ".global")) { char *g = cl_asm_word (s, &p); if (g[0]) cl_set (&globl, g); if (g[0] && C->cu) cl_push (&C->cu->asmglobl, cl_n (g)); }
    else if (cl_eq (w, ".set") || cl_eq (w, ".equ")) {
      nm = cl_asm_word (s, &p);
      while (s[p] == ' ' || s[p] == '\t') p++;
      if (s[p] == ',') { p++; v = cl_asm_word (s, &p); }
    } else if (w[0]) {
      long q = p;
      while (s[q] == ' ' || s[q] == '\t') q++;
      if (s[q] == '=') { q++; nm = w; v = cl_asm_word (s, &q); p = q; }
    }
    /* (.set N, T + K of a .globl N, T a name: a data alias at an offset, vtables.c's _IO_wfile_jumps of
       __io_vtables + 840 (declare_object_symbol_alias): N: / alias / T / K; libio's tst-vtables-interposed) */
    if (nm && v && v[0] && !cl_digit (v[0]) && cl_val (&globl, nm)) {
      long q = p;
      char *k;
      while (s[q] == ' ' || s[q] == '\t') q++;
      if (s[q] == '+') {
        q++;
        k = cl_asm_word (s, &q);
        while (s[q] == ' ' || s[q] == '\t') q++;
        if (k[0] && cl_digit (k[0]) && q == e) {
          long d = 0, okk = 1;
          while (k[d]) { if (!cl_digit (k[d])) okk = 0; d++; }
          if (okk) {
            struct cl_list *x = cl_l ();
            cl_push (x, cl_n (k));
            cl_put (&C->asmoff, nm, cl_nl (v, x));
            cl_put (&C->asmoff, cl_cat (nm, " unit"), (void *) C->cu);
          }
        }
      }
    }
    if (nm && v && v[0] && cl_digit (v[0]) && cl_val (&globl, nm)) {
      long q = 0, ok = 1;
      while (v[q]) { if (!cl_digit (v[q])) ok = 0; q++; }
      while (s[p] == ' ' || s[p] == '\t') p++;
      if (ok && p == e) cl_put (&C->absdef, nm, cl_nl (v, cl_l ()));
      if (ok && p == e) cl_put (&C->absdef, cl_cat (nm, " unit"), (void *) C->cu);
      if (ok && p == e && C->cu) cl_push (&C->cu->absnames, cl_n (nm));
    }
    at = e;
    if (s[at] == '\\') at++;
    if (s[at]) at++;
  }
}
/* an asm-form ifunc, the names of the file-scope asm's .type NAME, %gnu_indirect_function (or @): the function of
   asm name NAME is its resolver (elf's ifuncmod1.c: void *foo_ifunc (void) __asm__ ("foo"); __asm__ (".type foo,
   %gnu_indirect_function"); void *foo_ifunc (void) { ... }), which cl_pass_one makes an ifunc NAME of it */
static void cl_asm_ifuncs (char *s)
{
  long i = 0;
  while (s[i]) {
    long j, e;
    if (!cl_starts (s + i, ".type") || (i > 0 && (cl_alpha (s[i - 1]) || cl_digit (s[i - 1]) || s[i - 1] == '.'))) { i++; continue; }
    j = i + 5;
    if (s[j] != ' ' && s[j] != '\t') { i++; continue; }
    while (s[j] == ' ' || s[j] == '\t') j++;
    e = j;
    while (cl_alpha (s[e]) || cl_digit (s[e]) || s[e] == '.' || s[e] == '$') e++;
    if (e > j) {
      long k = e;
      while (s[k] == ' ' || s[k] == '\t') k++;
      if (s[k] == ',') {
        k++;
        while (s[k] == ' ' || s[k] == '\t') k++;
        if ((s[k] == '%' || s[k] == '@') && cl_starts (s + k + 1, "gnu_indirect_function")) cl_set (&C->ifasm, cl_copy ((unsigned char *) s + j, e - j));
      }
    }
    i = e > i ? e : i + 1;
  }
}
static void cl_file_asm (struct node *n)
{
  struct cs_buf b;
  long i = 0, j;
  char *s;
  cs_b_init (&b);
  while (i < n->count && !cs_is (n->kids[i], ":")) {
    struct node *k = n->kids[i];
    if (cs_is (k, "str")) { long m = 0; while (m < k->count) { struct cs_buf t; cs_b_init (&t); cs_tok_bytes (k->kids[m], &t); cs_b_bytes (&b, t.p + 1, t.n - 2); m++; } }
    else if (k->len && k->text[0] == '"') { struct cs_buf t; cs_b_init (&t); cs_tok_bytes (k, &t); cs_b_bytes (&b, t.p + 1, t.n - 2); }
    i++;
  }
  s = cl_copy (b.p, b.n);
  cl_asm_absdefs (s);
  cl_asm_ifuncs (s);
  i = 0;
  while (s[i] == ' ' || s[i] == '\t') i++;
  j = i;
  while (cl_alpha (s[j]) || cl_digit (s[j]) || s[j] == '.') j++;
  if (j > i) {
    long e = j, x;
    while (s[e] == ' ' || s[e] == '\t') e++;
    if (s[e] == '=') {
      e++;
      while (s[e] == ' ' || s[e] == '\t') e++;
      x = e;
      while (cl_alpha (s[x]) || cl_digit (s[x]) || s[x] == '.') x++;
      if (x > e) {
        long y = x;
        while (s[y] == ' ' || s[y] == '\t') y++;
        if (!s[y]) cl_put (&C->own, cl_copy ((unsigned char *) s + i, j - i), cl_copy ((unsigned char *) s + e, x - e));
      }
    }
  }
}
static struct cs_ex *cl_p (struct cs_ex *e);
static int cl_int_const (struct cs_ex *n, long long *v);
static int cl_same_text (unsigned char *a, long na, unsigned char *b, long nb)
{
  long i = 0;
  if (na != nb) return 0;
  while (i < na) { if (a[i] != b[i]) return 0; i++; }
  return 1;
}
static int cl_same_def (struct cs_rec *a, struct cs_rec *b)
{
  if (a == b) return 1;
  return cl_same_text (a->dtext, a->dlen, b->dtext, b->dlen);
}
/* the end of the token at offset e (1 on): a word or number (its exponent's sign too), a text or character, or one character */
static long cl_tok_end (long e)
{
  unsigned char *p = T->src + e - 1;
  long i = 0;
  if (*p == '"' || *p == '\'') {
    unsigned char q = *p;
    i = 1;
    while (p[i] && p[i] != q) { if (p[i] == '\\' && p[i + 1]) i++; i++; }
    return e + i + (p[i] ? 1 : 0);
  }
  if (!cl_alpha (*p) && !cl_digit (*p) && *p != '.') return e + 1;
  while (cl_alpha (p[i]) || cl_digit (p[i]) || p[i] == '.'
         || ((p[i] == '+' || p[i] == '-') && i && (p[i - 1] == 'e' || p[i - 1] == 'E' || p[i - 1] == 'p' || p[i - 1] == 'P') && (cl_digit (*p) || *p == '.'))) i++;
  return e + i;
}
/* the text of a function's or a variable's definition: from its specifiers to its last token (def_text, clang's range),
   a variable's with that token: clang's range ends where it begins, and two units' static const double big, 0x1.8p45
   and 0x1.8p36, were one (arm's cos, sin: c2ff.pl shares them still, gen/c2ffknown.pl) */
static void cl_def_text (struct cs_top *t)
{
  struct cs_decl *d = t->d;
  long b = 0, e = 0;
  if (!d || d->dtext) return;
  if (t->specs) b = c_off_of (t->specs);
  if (t->src) e = c_off_of (t->src);
  if (e && t->k == TOP_VAR) e = cl_tok_end (e);
  if (b && e && e >= b) { d->dtext = T->src + b - 1; d->dlen = e - b; }
  else { d->dtext = (unsigned char *) ""; d->dlen = 0; }
}
static char *cl_td_key (struct cs_ty *t);
/* whether a type reaches, through its typedefs, pointers, arrays and a function's types, a record or enum this unit and unit v
   have otherwise: one has it of its own (ty_otherwise) */
static int cl_ty_otherwise (struct cs_ty *t, struct cl_unit *v, int depth)
{
  while (t && depth < 32) {
    if (t->k == TY_STRUCT || t->k == TY_UNION || t->k == TY_ENUM) {
      struct cs_rec *r = t->rec;
      char *k = 0, *a, *c;
      if (r && r->tag) k = cl_cat3 (cl_rec_kind (r), " ", cl_copy (r->tag, r->tlen));
      else if (r && r->td) k = cl_cat3 (cl_rec_kind (r), " ", cl_copy (r->td, r->tdlen));
      if (!k) return 0;
      a = cl_get (&C->ownrec, k);
      c = cl_get (&v->ownrec, k);
      return !cl_eq (a ? a : "", c ? c : "");
    }
    if (t->k == TY_FUNC) {
      long i = 0;
      while (i < t->np) { if (cl_ty_otherwise (t->ps[i], v, depth + 1)) return 1; i++; }
    }
    t = t->to;
    depth++;
  }
  return 0;
}
/* whether a definition's text names, in this unit, what it does not in unit v: a record either has of its own, or a typedef (names_otherwise),
   or a name one of them has as its own (a static named with its unit: coreutils' test.c and lbracket.c, which includes it, each
   with its static argv, test.c's named argv UNIT; their three_arguments, one text, was shared, lbracket's, which reads lbracket's
   argv: ttpc's test read 0, SIGSEGV) */
static int cl_names_otherwise (unsigned char *p, long n, struct cl_unit *v)
{
  long i = 0;
  if (!C->ownrec.count && !C->owntd.count && !v->ownrec.count && !v->owntd.count && !C->own.count && !v->own.count) return 0;
  while (i < n) {
    long b = i;
    char *w;
    if (!cl_alpha (p[i]) && !cl_digit (p[i])) { i++; continue; }
    while (i < n && (cl_alpha (p[i]) || cl_digit (p[i]))) i++;
    if (cl_digit (p[b])) continue;
    w = cl_copy (p + b, i - b);
    if (cl_eq (w, "struct") || cl_eq (w, "union")) {
      long j = i;
      while (j < n && (p[j] == ' ' || p[j] == '\n' || p[j] == '\t' || p[j] == '\r' || p[j] == '\f' || p[j] == '\v')) j++;
      if (j > i && j < n && cl_alpha (p[j])) {
        long e = j;
        char *k, *a, *c;
        while (e < n && (cl_alpha (p[e]) || cl_digit (p[e]))) e++;
        k = cl_cat3 (w, " ", cl_copy (p + j, e - j));
        a = cl_get (&C->ownrec, k);
        c = cl_get (&v->ownrec, k);
        if (!cl_eq (a ? a : "", c ? c : "")) return 1;
        i = e;
        continue;
      }
    }
    {
      struct cs_ty *a = cl_get (&C->owntd, w), *c = cl_get (&v->owntd, w);
      if ((a || c) && !(a && c && cl_eq (cl_td_key (a), cl_td_key (c)))) return 1;
    }
    {
      char *a = cl_get (&C->own, w), *c = cl_get (&v->own, w);
      if ((a || c) && !cl_eq (a ? a : "", c ? c : "")) return 1;
    }
  }
  return 0;
}
/* whether a static function's text names a typedef both units share whose record or enum one of them has of its own
   (typedefs_otherwise): gnulib's gl_list_t, struct gl_list_impl *, each list unit's struct of its own; GnuTLS's
   gl_linked_list.c and gl_linkedhash_list.c had one text of the static gl_linked_iterator, shared: the linked list's
   iterator took the hash list's root, gnutls-serv SIGSEGV. (A record's text is not looked at so: a record shared by
   every unit but the first, which has one of its typedefs' records of its own, would be each unit's own) */
static int cl_typedefs_otherwise (unsigned char *p, long n, struct cl_unit *v)
{
  long i = 0;
  if (!C->ownrec.count && !v->ownrec.count) return 0;
  while (i < n) {
    long b = i;
    char *w;
    struct cs_ty *t;
    if (!cl_alpha (p[i]) && !cl_digit (p[i])) { i++; continue; }
    while (i < n && (cl_alpha (p[i]) || cl_digit (p[i]))) i++;
    if (cl_digit (p[b])) continue;
    w = cl_copy (p + b, i - b);
    if (cl_get (&C->owntd, w) || cl_get (&v->owntd, w)) continue;
    t = cl_get (&C->typedef_t, w);
    if (t && cl_ty_otherwise (t, v, 0)) return 1;
  }
  return 0;
}
/* (a unit's constructor list, where its static takes another name) */
static void cl_static_ctor (struct cl_unit *v, char *name, char *ok)
{
  long i = 0;
  while (i < v->ctors.n) { if (cl_eq ((char *) v->ctors.v[i]->text, name)) v->ctors.v[i] = cl_n (ok); i++; }
}
static int cl_extern_inline (struct cs_decl *d) { return (d->inl || (d->sp && d->sp->inl)) && d->sc == SC_EXTERN; }
static int cl_tree_plain (char *name);
static int cl_tree_type (char *n) { char *f = cl_get (&C->treefile, n); return f && cl_eq (f, "types.ff"); }
/* the name a static takes that another unit defines otherwise: its own, named with the unit (own_name) */
/* the name a program's function or variable goes by: its asm label (__asm__ ("rpl_printf")) where it has one of its own, else its C name (as cl_pass's own map) */
static char *cl_own_asm (char *name, struct cs_decl *d)
{
  char *a;
  if (C->program && d->sp && d->sp->asmlabel && !cl_eq (d->sp->asmlabel, name) && !cl_starts (d->sp->asmlabel, "__GI_")) return d->sp->asmlabel;
  /* (the label is on the header's declaration, the definition after it has none of its own; the unit's own
     declaration: arm's support/timespec.h labels timespec_sub timespec_sub_time64 in the -time64 units, and
     timespec-sub.c's timespec_sub, of a unit of none, took that name: misc's tst-adjtimex ... unknown function) */
  a = cl_get (&C->asml, cl_cat3 (name, " ", cl_unit_name ()));
  if (a && d->sc != SC_STATIC) return a;
  return name;
}
static char *cl_own_name (struct cl_map *map, char *name, struct cs_decl *d)
{
  struct cs_decl *old;
  char *k;
  /* (a static, or a name of the tree's that is a static there or a type there: bc's flex yyalloc, glibc's union yyalloc) */
  if (C->treedefs.count && (d->sc == SC_STATIC || cl_val (&C->treestatic, cl_ffname (name)) || cl_tree_type (cl_ffname (name))) && cl_val (&C->treedefs, cl_ffname (name))) {
    /* (an external another unit has defined already under its name: the same one, the first's, as the linker takes
       the first archive member's: coreutils' expand-common.c in expand's and unexpand's archives, int exit_status,
       expand's main read unexpand's) */
    if (d->sc != SC_STATIC) { char *e = cl_get (&C->extown, name); if (e) { cl_put (&C->own, name, e); return e; } }
    k = cl_cat3 (name, " ", cl_unit_name ());
    cl_put (&C->own, name, k);
    if (d->sc != SC_STATIC) cl_put (&C->extown, name, k);
    return k;
  }
  old = cl_get (map, name);
  /* (a static whose name another unit has for the other kind, a function's and a global's: coreutils'
     single program has cksum.c's static function output_file and dd.c's static output_file; one name, one
     of them left out, the other's uses called it: the static takes its unit's name) */
  if (!old && d->sc == SC_STATIC && C->treedefs.count) {
    struct cs_decl *o2 = cl_get (map == &C->fn ? &C->var : &C->fn, name);
    if (o2 && o2->unit != C->cu) {
      char *kk = cl_cat3 (name, " ", cl_unit_name ());
      cl_put (&C->own, name, kk);
      return kk;
    }
  }
  if (!old) return name;
  if (old->unit == C->cu || (d->sc != SC_STATIC && old->sc != SC_STATIC)) return name;
  /* (a static and another unit's external of one name are two things: the external has the name, the static its unit's: elf/dl-gcs.c's warn) */
  if (d->sc != SC_STATIC) {
    struct cl_shared *s = cl_get (&C->plainstatic, name);
    struct cl_unit *v = old->unit;
    char *ok = cl_cat3 (name, " ", cl_unit_name_of (v));
    cl_put (&v->own, name, ok);
    cl_put_new (map, ok, old);
    cl_static_ctor (v, name, ok);
    if (cl_has (&C->ctor, name)) { cl_put (&C->ctor, ok, cl_get (&C->ctor, name)); cl_del (&C->ctor, name); }
    while (s) {
      /* (the units that share it, the same text: all the first's, one function) */
      v = (struct cl_unit *) s->key;
      cl_put (&v->own, name, ok);
      cl_static_ctor (v, name, ok);
      s = s->nxt;
    }
    cl_del (&C->plainstatic, name);
    cl_del (map, name);
    return name;
  }
  if (old->sc != SC_STATIC) {
    k = cl_cat3 (name, " ", cl_unit_name ());
    cl_put (&C->own, name, k);
    return k;
  }
  /* (one definition for the units whose static has the same text: a function's or read-only data's
     alone; a writable static object is each unit's own, as C has it: glibc's units' static locks) */
  if ((map == &C->fn || (cs_quals (d->t) & Q_CONST)) && cl_same_text (d->dtext, d->dlen, old->dtext, old->dlen) && !cl_names_otherwise (d->dtext, d->dlen, old->unit)
      && !(map == &C->fn && cl_typedefs_otherwise (d->dtext, d->dlen, old->unit))) {
    struct cl_shared *s = alloc (sizeof (struct cl_shared));
    s->key = (char *) C->cu;
    s->nxt = cl_get (&C->plainstatic, name);
    cl_put (&C->plainstatic, name, s);
    return name;
  }
  k = cl_cat3 (name, " ", cl_unit_name ());
  cl_put (&C->own, name, k);
  return k;
}
static void cl_rec_own (char *key, struct cs_rec *d)
{
  char *ownk = cl_cat3 (key, " ", cl_unit_name ());
  cl_put_new (&C->rec, ownk, d);
  cl_put_new (&C->recunit, ownk, C->cu);
  cl_put (&C->ownrec, key, ownk);
}
static void cl_own_anon_fields (struct cs_rec *r, char *rname);
/* a record tag's definition: the first is everyone's; a unit that defines it otherwise has its own, named with the unit (reg_rec): 1 where it is the first */
static int cl_reg_rec (char *key, struct cs_rec *d)
{
  struct cs_rec *o = cl_get (&C->rec, key);
  struct cl_unit *ru;
  if (!o) { cl_put (&C->rec, key, d); cl_put (&C->recunit, key, C->cu); return 1; }
  ru = cl_get (&C->recunit, key);
  if (!ru || ru == C->cu) return 0;
  /* (C++, Q23: a class of an unnamed namespace is its unit's own, another unit's of that name and fields too: two classes,
     two type_infos, as g++'s, each with its own methods; named with its unit, as one defined otherwise) */
  if (C->cu && C->cu->t && C->cu->t->cxx && (d->unnamed || o->unnamed) && d != o) {
    cl_rec_own (key, d);
    { char *kn = key; while (*kn != ' ') kn++; cl_own_anon_fields (d, cl_cat3 (kn + 1, " ", cl_unit_name ())); }
    return 0;
  }
  if (cl_same_def (d, o)) {
    struct cl_shared *s = alloc (sizeof (struct cl_shared));
    s->key = key; s->d = d; s->nxt = C->cu->shared; C->cu->shared = s;
    return 0;
  }
  /* (C++: a class two C++ units define otherwise is no program, C++'s one-definition rule: csema stops naming both
     units (C's way, each unit's own, would give one class two layouts); not a class of a function or of an unnamed
     namespace, which is its unit's own) */
  if (C->cu && C->cu->t && C->cu->t->cxx && ru->t && ru->t->cxx && !d->infn && !o->infn && !d->unnamed && !o->unnamed)
    cs_fail (cl_cat3 (cl_cat3 ("two units define ", key, " otherwise (C++'s one-definition rule): "), cl_unit_name_of (ru), cl_cat (" and ", cl_unit_name ())), 0);
  cl_rec_own (key, d);
  /* (its fields' anonymous records and enums its own too, as own_by_names's: liblzma's stream_decoder_mt.c,
     struct lzma_stream_coder { enum { ... SEQ_ERROR } sequence; ... }, a tag another unit has otherwise) */
  { char *kn = key; while (*kn != ' ') kn++; cl_own_anon_fields (d, cl_cat3 (kn + 1, " ", cl_unit_name ())); }
  return 0;
}
/* the anonymous records of the fields of a unit's own by names are that unit's too (own_anon_fields) */
static void cl_own_anon_fields (struct cs_rec *r, char *rname)
{
  struct cs_inner *i = r->in_first;
  struct cs_rec *last = 0;
  while (i) {
    if (i->r) last = i->r;
    else if (i->f->name && i->f->nlen && last && !last->tag && last->k == TY_ENUM && C->cu) {
      /* (the own record's anonymous enum of a field, its own too: liblzma's stream_decoder_mt.c, typedef struct
         { enum { ... SEQ_ERROR } sequence; ... } lzma_stream_coder, of the unit's name: the field was an int and its
         constants nowhere, ttpc unknown name: SEQ_ERROR) */
      struct cs_rec *in = cl_anon_in (i->f->t);
      if (in) {
        char *key = cl_anon_key (in), *name = cl_cat3 (rname, " ", cl_copy (i->f->name, i->f->nlen));
        char *tag = cl_cat ("enum ", name);
        long q = 0;
        cl_put (&C->ownanon, key, tag);
        cl_put_new (&C->enumd, tag, last);
        cl_put_new (&C->tagname, tag, name);
        cl_index_enum (last);
        while (q < last->nenums) { cl_put (&C->enumof, cl_dn (last->enums[q]), tag); q++; }
        last = 0;
      }
    } else if (i->f->name && i->f->nlen && last && !last->tag && last->k != TY_ENUM) {
      struct cs_rec *in = cl_anon_in (i->f->t);
      if (in) {
        char *key = cl_anon_key (in), *kind = cl_rec_kind (last);
        char *name = cl_cat3 (rname, " ", cl_copy (i->f->name, i->f->nlen));
        char *tag = cl_cat3 (kind, " ", name);
        cl_put (&C->ownanon, key, tag);
        cl_put_new (&C->rec, tag, last);
        cl_put_new (&C->recunit, tag, C->cu);
        cl_own_anon_fields (last, name);
        last = 0;
      }
    }
    i = i->nxt;
  }
}
/* a unit's records of the first's text: its own too where they name otherwise, until there are no more (own_by_names) */
static void cl_own_by_names (void)
{
  int more = 1;
  while (more) {
    struct cl_shared *s = C->cu->shared;
    more = 0;
    while (s) {
      if (!cl_get (&C->ownrec, s->key) && cl_names_otherwise (s->d->dtext, s->d->dlen, cl_get (&C->recunit, s->key))) {
        cl_rec_own (s->key, s->d);
        { char *kn = s->key; while (*kn != ' ') kn++; cl_own_anon_fields (s->d, cl_cat3 (kn + 1, " ", cl_unit_name ())); }
        more = 1;
      }
      s = s->nxt;
    }
  }
}
static void cl_pass_tags (struct cs_decl *d, char *fk)
{
  long i = 0;
  while (i < d->ntags) {
    struct cs_rec *t = d->tags[i];
    if (t->k == TY_ENUM) cl_index_enum (t);
    else if (t->tag) {
      char *nm = cl_copy (t->tag, t->tlen), *key = cl_cat3 (cl_rec_kind (t), " ", nm);
      struct cs_rec *o = cl_get (&C->rec, key);
      /* (C++, Q23: a class of a name an earlier class of the function has, in another block, is another class, as
         Itanium's discriminator says (L_0): named with the function and its number, L' f 2, L' f 3; by its address) */
      long nth = 0, q = 0;
      while (C->cu && C->cu->t && C->cu->t->cxx && fk && q < i) {
        struct cs_rec *y = d->tags[q++];
        long b = 0;
        if (y->k == TY_ENUM || !y->tag || y->tlen != t->tlen) continue;
        while (b < y->tlen && y->tag[b] == t->tag[b]) b++;
        if (b == y->tlen) nth++;
      }
      if (nth) {
        char *ownk = cl_cat3 (cl_cat3 (key, " ", cl_ffname (fk)), " ", cl_num (nth + 1));
        cl_put_new (&C->rec, ownk, t);
        cl_put_new (&C->recunit, ownk, C->cu);
        cl_put (&C->ownfnof, ownk, fk);
        cl_put (&C->recnth, cl_num ((long long) (long) t), ownk);
        cl_put (&C->tagname, ownk, cl_cat3 (cl_cat3 (cl_ffname (nm), " ", cl_ffname (fk)), " ", cl_num (nth + 1)));
        i++;
        continue;
      }
      /* (a tag that another function of the unit defines otherwise is this function's own, named with it; in C++ one
         defined alike too: two functions' classes are two classes, two type_infos (Q23)) */
      if (fk && o && o != t && cl_get (&C->recunit, key) == C->cu && ((C->cu->t && C->cu->t->cxx) || !cl_same_def (t, o))) {
        char *ownk = cl_cat3 (key, " ", cl_ffname (fk));
        cl_put_new (&C->rec, ownk, t);
        cl_put_new (&C->recunit, ownk, C->cu);
        cl_put (&C->ownfn, cl_cat3 (fk, "\t", key), ownk);
        cl_put (&C->ownfnof, ownk, fk);
        /* (C++: its name outside the function too, by its address, as L' f 2's: its members', a destructor's ~L' f) */
        if (C->cu->t && C->cu->t->cxx && t->k != TY_ENUM) {
          cl_put (&C->recnth, cl_num ((long long) (long) t), ownk);
          cl_put (&C->tagname, ownk, cl_cat3 (cl_ffname (nm), " ", cl_ffname (fk)));
        }
      } else if (cl_reg_rec (key, t)) {
        cl_anon_fields (t, nm);
        if (fk) cl_put (&C->recfn, key, fk);
      }
    }
    i++;
  }
}
/* a type's spelling, under the typedef names at its top (c2ff.pl's qt: desugaredQualType) */
static char *cl_td_key (struct cs_ty *t)
{
  struct cs_buf b;
  while (t->k == TY_TYPEDEF) t = t->to;
  cs_b_init (&b);
  cs_p_ty (&b, t, 1);
  return cl_copy (b.p, b.n);
}
static void cl_pass_typedef (struct cs_decl *d, char *name)
{
  struct cs_ty *c = cs_canon (d->t);
  char *was = cl_get (&C->typedef_k, name), *q;
  cl_set (&C->typedefs, name);
  if ((c->k == TY_STRUCT || c->k == TY_UNION || c->k == TY_ENUM) && !c->rec->tag && c->rec->td && same (c->rec->td, c->rec->tdlen, name)) {
    if (c->k == TY_ENUM) {
      /* a typedef of an anonymous enum: the enum takes its name */
      long i = 0;
      char *tag = cl_cat ("enum ", name);
      struct cs_rec *o = cl_get (&C->enumd, tag);
      /* (another unit's of that name otherwise, neither one's constants all the other's: this unit's own, named with
         it: liblzma's stream_encoder_mt.c's and stream_decoder_mt.c's worker_state, THR_EXIT 4 and 2: decoder_mt's
         constants named with it were written nowhere, ttpc unknown name: THR_RUN) */
      /* (a struct or union tag of that name: in C two names, here both X: the enum the unit's own, named with it, as
         another unit's enum of other constants; curl's h1_tunnel_state of the other order, cl_pass_one) */
      int rectag = !o && (cl_get (&C->rec, cl_cat ("struct ", name)) || cl_get (&C->rec, cl_cat ("union ", name)));
      if (C->cu && (rectag || (o && o != c->rec && !cl_same_enum (o, c->rec) && !cl_enum_more (o, c->rec)))) {
        char *ownk = cl_cat3 (tag, " ", cl_unit_name ());
        cl_put (&C->ownrec, tag, ownk);
        cl_put_new (&C->enumd, ownk, c->rec);
        cl_put_new (&C->tagname, ownk, cl_cat3 (cl_ffname (name), " ", cl_unit_name ()));
        while (i < c->rec->nenums) { cl_put (&C->enumof, cl_dn (c->rec->enums[i]), ownk); i++; }
        return;
      }
      cl_set_enumd (tag, c->rec);
      cl_put_new (&C->tagname, tag, cl_ffname (name));
      if (!was) { cl_put (&C->typedef_k, name, tag); cl_put (&C->typedef_t, name, d->t); }
      while (i < c->rec->nenums) { cl_put (&C->enumof, cl_dn (c->rec->enums[i]), tag); i++; }
      return;
    }
    /* a typedef of an anonymous struct or union: the record is its tag */
    q = cl_cat3 (cl_rec_kind (c->rec), " ", name);
    cl_reg_rec (q, c->rec);
    cl_anon_fields (c->rec, name);
    if (!was || cl_eq (was, "void")) { cl_put (&C->typedef_k, name, q); cl_put (&C->typedef_t, name, d->t); was = q; }
    if (!cl_eq (was, q)) cl_put (&C->owntd, name, d->t);
    return;
  }
  q = cl_td_key (d->t);
  if (!was || cl_eq (was, "void")) { cl_put (&C->typedef_k, name, q); cl_put (&C->typedef_t, name, d->t); was = q; }
  if (!cl_eq (was, q) && !cl_eq (q, "void")) cl_put (&C->owntd, name, d->t);
}
static void cl_pass_one (struct cs_top *t)
{
  struct cs_decl *d = t->d;
  char *name, *fkey = 0, *ifres = 0;
  if (t->k == TOP_ENUM || t->k == TOP_REC) {
    struct cs_rec *r = t->r;
    if (r->k == TY_ENUM) cl_index_enum (r);
    if (!r->tag) { C->lastanon = r; return; }
    name = cl_copy (r->tag, r->tlen);
    if (r->k == TY_ENUM) cl_set_enumd (cl_cat ("enum ", name), r);
    else {
      char *key = cl_cat3 (cl_rec_kind (r), " ", name);
      char *f = cl_get (&C->recfn, key);
      /* (a tag a function of the unit defined first, otherwise, is that function's own, the unit's the global one) */
      if (f) {
        struct cs_rec *o = cl_get (&C->rec, key);
        cl_put (&C->recfn, key, 0);
        if (cl_get (&C->recunit, key) == C->cu && !cl_same_def (r, o)) {
          char *ownk = cl_cat3 (key, " ", cl_ffname (f));
          cl_put_new (&C->rec, ownk, o);
          cl_put_new (&C->recunit, ownk, C->cu);
          cl_put (&C->ownfn, cl_cat3 (f, "\t", key), ownk);
          cl_put (&C->ownfnof, ownk, f);
          cl_put (&C->rec, key, r);
          cl_anon_fields (r, name);
          return;
        }
      }
      /* (a tag that a typedef of an anonymous record names too, of other fields: in C two names, here both struct X
         (the typedef's record is its tag): the tag the unit's own, named with it; nptl's tst-guard1's struct stack_t
         beside signal.h's typedef struct { ... } stack_t) */
      {
        struct cs_rec *o = cl_get (&C->rec, key);
        char *et = cl_get (&C->tagname, cl_cat ("enum ", name));
        if (o && o != r && !o->tag && o->td && !cl_same_def (r, o)) { cl_rec_own (key, r); cl_anon_fields (r, name); return; }
        /* (a tag a typedef of an anonymous enum names too: in C two names, here both X: the tag the unit's own,
           named with it; curl's cf-h1-proxy.c, typedef enum { H1_TUNNEL_INIT, ... } h1_tunnel_state beside struct
           h1_tunnel_state { ... h1_tunnel_state tunnel_state; }: one name, the struct had itself for a field, ttpc's
           layout of it never ended) */
        if (C->cu && !o && et && cl_eq (et, cl_ffname (name))) { cl_rec_own (key, r); cl_anon_fields (r, name); return; }
      }
      if (cl_reg_rec (key, r)) cl_anon_fields (r, name);
    }
    return;
  }
  if (t->k == TOP_ASM) { cl_file_asm (t->src); return; }
  if (t->k == TOP_WEAK) {
    /* #pragma weak name */
    char *s = nd_cstr (t->src);
    long i = 0;
    if (s[i] == '#') i++;
    while (s[i] == ' ') i++;
    if (cl_starts (s + i, "pragma")) {
      i = i + 6;
      while (s[i] == ' ') i++;
      if (cl_starts (s + i, "weak ")) {
        long j;
        i = i + 5;
        while (s[i] == ' ') i++;
        j = i;
        while (cl_alpha (s[j]) || cl_digit (s[j])) j++;
        if (j > i) {
          char *nm = cl_copy ((unsigned char *) s + i, j - i);
          struct cs_decl *now = cl_get (&C->lastdecl, nm);
          cl_set (&C->pragma_weak, nm);
          if (C->cu && !cl_val (&C->cu->wcand, nm)) { cl_set (&C->cu->wcand, nm); cl_push (&C->cu->wcl, cl_n (nm)); }
          if (now) cl_put_new (&C->weak, nm, now);
        }
      }
    }
    return;
  }
  name = cl_dn (d);
  d->unit = C->cu;
  cl_def_text (t);
  if (d->k == DK_VAR || d->k == DK_FUNC) cl_put (&C->lastdecl, name, d);
  if (d->k == DK_VAR && C->lastanon) {
    struct cs_rec *an = cl_anon_in (d->t);
    if (an) {
      char *key = cl_anon_key (an), *kind = cl_rec_kind (C->lastanon), *tn = cl_cat3 (name, " ", kind);
      if (!cl_has (&C->anon_tag, key)) {
        cl_put (&C->anon_tag, key, cl_cat3 (kind, " ", tn));
        cl_put (&C->anon_name, key, tn);
      }
      if (C->lastanon->k == TY_ENUM) {
        long i = 0;
        char *atag = cl_get (&C->anon_tag, key);
        cl_put_new (&C->enumd, cl_cat ("enum ", tn), C->lastanon);
        cl_put_new (&C->tagname, atag, cl_get (&C->anon_name, key));
        while (i < C->lastanon->nenums) { cl_put (&C->enumof, cl_dn (C->lastanon->enums[i]), atag); i++; }
      } else {
        cl_put_new (&C->rec, cl_cat3 (kind, " ", tn), C->lastanon);
        cl_anon_fields (C->lastanon, tn);
      }
    }
  }
  /* (an asm-form ifunc's resolver, cl_asm_ifuncs: the definition of asm name NAME keeps its own name, and NAME is an
     ifunc of it, its type a declaration's of NAME (cl_reach); the label was on a declaration before it, or on it) */
  if (t->k == TOP_FN && C->program && !d->body && !(d->sp && d->sp->asmlabel)) cl_put_new (&C->ifdecl, name, d);
  if (t->k == TOP_FN && C->program && d->body && C->cu) {
    char *l = d->sp && d->sp->asmlabel ? d->sp->asmlabel : cl_get (&C->own, name);
    if (l && !cl_eq (l, name) && cl_val (&C->ifasm, l)) {
      if (d->sp) d->sp->asmlabel = 0;
      cl_put (&C->own, name, name);
      cl_put (&C->asml, cl_cat3 (name, " ", cl_unit_name ()), name);
      ifres = l;
    }
  }
  /* a program's function C names by another asm name: the unit's calls are of that name (not glibc's __GI_ names) */
  if ((t->k == TOP_FN || (t->k == TOP_VAR && d->k == DK_VAR && d->sc != SC_REGISTER)) && C->program && d->sp && d->sp->asmlabel && !cl_eq (d->sp->asmlabel, name) && !cl_starts (d->sp->asmlabel, "__GI_")) { cl_put (&C->own, name, d->sp->asmlabel); if (d->sc != SC_STATIC) cl_put (&C->asml, cl_cat3 (name, " ", cl_unit_name ()), d->sp->asmlabel); }
  if (d->sc == SC_REGISTER && d->sp && d->sp->asmlabel) { cl_put (&C->regvar, name, d->sp->asmlabel); return; }
  if ((d->k == DK_VAR || d->k == DK_FUNC) && ((d->sp && (d->sp->weak || d->sp->err)) || cl_val (&C->pragma_weak, name) || cl_val (&C->forceweak, name))) cl_put_new (&C->weak, name, d);
  /* (a weak reference: a name the unit declares weak and does not define, cl_wref) */
  if ((d->k == DK_VAR || d->k == DK_FUNC) && C->cu && ((d->sp && d->sp->weak) || cl_val (&C->pragma_weak, name)) && !cl_val (&C->cu->wcand, name)) { cl_set (&C->cu->wcand, name); cl_push (&C->cu->wcl, cl_n (name)); }
  if (C->cu && ((d->k == DK_FUNC && d->body) || (d->k == DK_VAR && d->sc != SC_EXTERN) || (d->sp && (d->sp->aliasee || d->sp->ifunc)))) cl_set (&C->cu->wdef, name);
  if (t->k == TOP_TYPEDEF) { cl_pass_typedef (d, name); return; }
  if (t->k == TOP_FN) {
    if (d->sp && d->sp->aliasee) { cl_put (&C->alias, name, d->sp->aliasee); cl_put (&C->aliasunit, name, C->cu); return; }
    if (d->sp && d->sp->ifunc) { cl_put (&C->ifunc, name, d); return; }
    /* (an always_inline extern inline of a program's header that its tree defines, the fortify wrappers of bits/stdio2.h
       and their kin: sprintf calling __builtin___sprintf_chk: gcc always inlines it, so the unit's calls of the name are
       its body's, which is the unit's own function, named with the unit as a static; the external's is the tree's) */
    if (d->body && C->program && C->treedefs.count && cl_extern_inline (d) && d->sp && d->sp->ainl && cl_val (&C->treedefs, cl_ffname (name)) && (cl_only_return (d) || cl_inl_body (d))) {
      char *k = cl_cat3 (name, " ", cl_unit_name ());
      cl_put (&C->own, name, k);
      cl_put (&C->ainlown, k, name);
      fkey = k;
      cl_put (&C->fn, k, d);
      cl_ps_names (d);
      cl_pass_tags (d, fkey);
      return;
    }
    /* (F-34 (A), L1: not where the tree's is a gnu_inline body of its own, static: then the unit's is its own too) */
    if (d->body && !(C->treedefs.count && cl_extern_inline (d) && cl_tree_plain (name))) {
      /* (a program's function defined under another asm name is that name's definition: gnulib's printf __asm__ ("rpl_printf"),
         which its callers in other units call by the asm name too) */
      char *k = cl_own_name (&C->fn, cl_own_asm (name, d), d);
      struct cs_decl *first;
      fkey = k;
      /* (gnu89's extern inline is no definition where a plain one exists: wctob of wchar.h calls __wctob_alias) */
      first = cl_get (&C->fn, k);
      /* (C++, Q10: a program's own operator new or delete replaces the C++ runtime's of the prelude, in any unit) */
      if (!first || (cl_extern_inline (first) && !cl_extern_inline (d)) || (first->rtop && !d->rtop)) cl_put (&C->fn, k, d);
      if (d->sp && d->sp->ctor) { cl_put (&C->ctor, k, d); cl_push (&C->cu->ctors, cl_n (k)); }
    }
    if (ifres && fkey && !cl_has (&C->ifunc, ifres)) {
      struct cs_decl *x = alloc (sizeof (struct cs_decl));
      struct cs_spec *xs = alloc (sizeof (struct cs_spec));
      *x = *d;
      if (d->sp) *xs = *d->sp;
      xs->ifunc = fkey;
      xs->asmlabel = 0;
      xs->ctor = 0;
      x->sp = xs;
      x->body = 0;
      x->hasbody = 0;
      x->sc = SC_EXTERN;
      x->prev = 0;
      cl_put (&C->ifunc, ifres, x);
      cl_set (&C->ifasm_def, ifres);
      cl_set (&C->cu->wdef, ifres);
    }
    cl_ps_names (d);
    cl_pass_tags (d, fkey);
    return;
  }
  /* a variable */
  if (d->sp && d->sp->aliasee) { cl_put (&C->alias, name, d->sp->aliasee); cl_put (&C->aliasunit, name, C->cu); return; }
  /* (a const integer global of a number: an array of it as count is of variable length, the same as of the number) */
  if (d->init && (cs_quals (d->t) & Q_CONST)) {
    int k = cs_kind (d->t);
    long long v;
    if (k == TY_CHAR || k == TY_SCHAR || k == TY_UCHAR || k == TY_SHORT || k == TY_USHORT || k == TY_INT || k == TY_UINT || k == TY_LONG || k == TY_ULONG || k == TY_LLONG || k == TY_ULLONG) {
      if (cl_int_const (cl_p (d->init), &v)) cl_make (&C->constint, name)->num = v;
    }
  }
  if (d->sc != SC_EXTERN || cl_val (&C->zero, name)) {
    char *k = cl_own_name (&C->var, cl_own_asm (name, d), d);
    if (d->sp && d->sp->used && C->cu) cl_push (&C->cu->used, cl_n (k));
    /* (one of .init_array and the like is on its unit's constructor list: wanted with the unit, as its constructors are) */
    if (!cl_has (&C->var, k) && d->sp && d->sp->section && cl_section_runs (d->sp->section) && C->cu) cl_push (&C->cu->ctors, cl_n (k));
    if (!cl_has (&C->var, k) && d->sp && d->sp->section && cl_section_name_ok (d->sp->section)) {
      /* (a global of a named section: reached with the section's bounds) */
      struct cl_list *l = cl_get (&C->section, d->sp->section);
      if (!l) { l = cl_l (); cl_put (&C->section, d->sp->section, l); }
      cl_push (l, cl_n (k));
    }
    cl_put_new (&C->var, k, d);
    /* (a tentative definition, then the definition with its value, in one unit: the second's (tar's sparse.c,
       static struct tar_sparse_optab const oldgnu_optab; before its = { ... }: the optab was zeros, an empty archive)) */
    {
      struct cs_decl *o = cl_get (&C->var, k);
      if (o && o != d && !o->init && d->init && o->unit == d->unit) cl_put (&C->var, k, d);
    }
  }
}
/* the unit's weak references (a name it declares weak and does not define)
   into the names some unit references weakly: a unit that defines one has
   it under with in every definition (cl_unit_with), as ld's member brings it */
static void cl_unit_weak (void)
{
  long i = 0;
  if (!C->cu) return;
  while (i < C->cu->wcl.n) {
    char *nm = (char *) C->cu->wcl.v[i]->text;
    if (!cl_val (&C->cu->wdef, nm) && !cl_val (&C->wrset, nm)) { cl_set (&C->wrset, nm); cl_push (&C->wrl, cl_n (nm)); }
    i++;
  }
}
/* (C++, Q5: the overloads of a name are its declarations in one scope (the master, 2026-12-11). A static's scope is
   its unit: one without another of its name there keeps its plain name (its key goes before the unit's names are
   taken, so a static of another unit's name is named with its unit, as before), one with them its types. An
   external's scope is the program's: its name, and whether the unit has others of it, noted for cl_vfree; a C
   function's name counts where a C++ unit declares it (extern "C"), not where only another unit or the tree has it) */
static void cl_v_unit (void)
{
  struct cs_top *t = T->top1;
  int ext = 0;
  if (!T->cxx) return;
  for (;;) {
    if (!t) { if (ext) return; ext = 1; t = T->ext1; continue; }
    if (t->k == TOP_FN && t->d && t->d->k == DK_FUNC && !t->d->cls) {
      struct cs_decl *d = t->d, *head = cs_lookup (d->name, d->nlen, 0);
      int more = head && head->k == DK_FUNC && cx_has_overloads (head);
      char *b = cl_copy (d->name, d->nlen);
      if (d->sc == SC_STATIC) { if (!more) d->mkey = 0; }
      else {
        if (more) cl_set (&C->vmany, b);
        if (d->mkey) { char *f = cl_get (&C->vfirst, b); if (!f) cl_put (&C->vfirst, b, d->mkey); else if (!cl_eq (f, d->mkey)) cl_set (&C->vmany, b); }
        else cl_set (&C->vplain, b);
      }
    }
    t = t->nxt;
  }
}
static void cl_pass (void)
{
  struct cs_top *t;
  struct cs_rec *r = T->allrec1;
  /* the anonymous records, named for their places (anon_places, places) */
  while (r) {
    if (r->k != TY_ENUM && !r->tag) {
      char *key = cl_anon_key (r);
      /* (without its column: struct at file:line) */
      long n = cstrlen (key);
      char *name;
      while (n > 0 && key[n - 1] != ':') n--;
      name = cl_cat ("at ", cl_copy ((unsigned char *) key, n - 1));
      name = cl_cat3 (cl_rec_kind (r), " ", name);
      if (!cl_has (&C->anon_tag, key)) {
        char *tag = cl_cat3 (cl_rec_kind (r), " ", name);
        /* (another place of the same line, defined otherwise: a macro that
           makes records of other fields on one line, tst-strtod4.c's
           TEST_STRTOD of float, double, long double: named with its column) */
        struct cs_rec *o = cl_get (&C->rec, tag);
        if (o && o != r && !cl_same_def (r, o)) {
          name = cl_cat3 (cl_rec_kind (r), " at ", key);
          tag = cl_cat3 (cl_rec_kind (r), " ", name);
        }
        cl_put (&C->anon_tag, key, tag);
        cl_put (&C->anon_name, key, name);
        cl_put_new (&C->rec, tag, r);
        cl_put_new (&C->recunit, tag, C->cu);
      } else {
        /* (the same place in another unit, defined otherwise there: a skeleton included with another type: that unit's own, named with it) */
        char *atag = cl_get (&C->anon_tag, key);
        struct cs_rec *o = cl_get (&C->rec, atag);
        struct cl_unit *ru = cl_get (&C->recunit, atag);
        if (o && ru && ru != C->cu && !cl_same_def (r, o)) {
          char *ownn = cl_cat3 (name, " ", cl_unit_name ());
          char *tag = cl_cat3 (cl_rec_kind (r), " ", ownn);
          cl_put (&C->ownanon, key, tag);
          cl_put_new (&C->rec, tag, r);
          cl_put_new (&C->recunit, tag, C->cu);
        }
      }
    }
    r = r->allnext;
  }
  C->lastdecl.tab = 0;
  C->lastdecl.count = 0;
  C->pragma_weak.tab = 0;
  C->pragma_weak.count = 0;
  cl_v_unit ();
  t = T->top1;
  while (t) { cl_pass_one (t); t = t->nxt; }
  t = T->ext1;
  while (t) { cl_pass_one (t); t = t->nxt; }
  cl_own_by_names ();
  cl_unit_weak ();
}
