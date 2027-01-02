/* Copyright (C) 2026 Nico Verrijdt
   This file is part of ttp. It is free software: you can redistribute it
   and/or modify it under the terms of the GNU General Public License as
   published by the Free Software Foundation, version 3 of the License.
   It comes with no warranty. See the file LICENSE for the full text.  */

/* cs.c: dev source of tools/csem.ff, the types and semantics of C (T3b)
   on cparse's tree: every declaration's and expression's type, the integer
   promotions and the usual arithmetic conversions, decay, lvalues, the
   implicit casts made explicit (as clang's kinds), sizeof and alignof,
   struct and union layout as the target's ABI lays them out, integer
   constant expressions folded. Its output: the lines csema -d writes
   (gen/clangsema.pl writes clang's), or the annotated tree. */
#include "c.h"
#include "cs.h"

enum {
  TY_VOID, TY_BOOL, TY_CHAR, TY_SCHAR, TY_UCHAR, TY_SHORT, TY_USHORT, TY_INT, TY_UINT, TY_LONG, TY_ULONG,
  TY_LLONG, TY_ULLONG, TY_INT128, TY_UINT128, TY_FLOAT16, TY_BF16, TY_HALF, TY_FLOAT, TY_DOUBLE, TY_LDOUBLE,
  TY_FLOAT128, TY_IBM128,
  /* fixed point (ISO/IEC TR 18037, arm's libgcc): TY_FX0 + size (0 short, 1, 2 long) + 3 accum + 6 unsigned + 12 _Sat */
  TY_FX0, TY_FXLAST = TY_FX0 + 23,
  TY_COMPLEX, TY_PTR, TY_ARRAY, TY_FUNC, TY_STRUCT, TY_UNION, TY_ENUM, TY_VECTOR,
  TY_ATOMIC, TY_BITINT, TY_UBITINT, TY_BUILTINFN, TY_SVE, TY_TYPEDEF, TY_TYPEOF, TY_N
};
enum { Q_CONST = 1, Q_VOLATILE = 2, Q_RESTRICT = 4, Q_FS = 8, Q_GS = 16 };
enum { DK_VAR, DK_FUNC, DK_TYPEDEF, DK_ENUMC, DK_PARAM };
enum { SC_NONE, SC_EXTERN, SC_STATIC, SC_AUTO, SC_REGISTER };
enum {
  E_ICE, E_CAST, E_REF, E_INT, E_CHR, E_FLT, E_STR, E_UN, E_BIN, E_CASS, E_COND, E_BCOND, E_OVE, E_CALL,
  E_MEM, E_IDX, E_SIZEOF, E_CONST, E_INIT, E_IVI, E_CLIT, E_STMTX, E_OFFSETOF, E_VAARG, E_PREDEF, E_ADDRLABEL,
  E_ATOMIC, E_TRAIT, E_OTHER, E_PAREN, E_GENERIC, E_FIX,
  E_CONSTRUCT,  /* C++: T (args) of a class with a constructor, a temporary: d the constructor, the kids its arguments */
  E_NEW,        /* C++ (Q10): new (op 0), new array (op 1), new in (op 2): resty the type built, d operator new (0 for new in);
                   the kids: the count (new array) or the address (new in) first, then the items (class values or values) */
  E_DELETE,     /* C++ (Q10): delete (op 0), delete array (op 1): its kid the address, resty the type it points at, d operator delete */
  E_DYNCAST,    /* C++ (Q23): a dynamic_cast checked when the program runs: its kid the value (an address of an object of a
                   dynamic class, or the object), t the type cast to (an lvalue of the class, to a reference), resty the
                   class cast to (0: void *, the most derived object's address) */
  E_TYPEID      /* C++ (Q23): typeid, a const std::type_info lvalue: resty the type (cv and reference left out); op 1: of the
                   object its kid, of a dynamic class, known when the program runs */
};
enum {
  CK_LVALUETORVALUE, CK_INTEGRALCAST, CK_FUNCTIONTOPOINTERDECAY, CK_ARRAYTOPOINTERDECAY, CK_NOOP, CK_BITCAST,
  CK_INTEGRALTOBOOLEAN, CK_NULLTOPOINTER, CK_BUILTINFNTOFNPTR, CK_POINTERTOINTEGRAL, CK_INTEGRALTOPOINTER, CK_TOVOID,
  CK_INTEGRALTOFLOATING, CK_FLOATINGTOINTEGRAL, CK_FLOATINGCAST, CK_FLOATINGTOBOOLEAN, CK_POINTERTOBOOLEAN, CK_TOUNION,
  CK_VECTORSPLAT, CK_INTEGRALREALTOCOMPLEX, CK_FLOATINGREALTOCOMPLEX, CK_FLOATINGCOMPLEXCAST, CK_INTEGRALCOMPLEXCAST,
  CK_FLOATINGCOMPLEXTOREAL, CK_INTEGRALCOMPLEXTOREAL, CK_FLOATINGCOMPLEXTOBOOLEAN, CK_INTEGRALCOMPLEXTOBOOLEAN,
  CK_FLOATINGCOMPLEXTOINTEGRALCOMPLEX, CK_INTEGRALCOMPLEXTOFLOATINGCOMPLEX, CK_NONATOMICTOATOMIC, CK_ATOMICTONONATOMIC,
  CK_LVALUEBITCAST, CK_ADDRESSSPACECONVERSION, CK_FIXEDPOINTCAST, CK_FIXEDPOINTTOBOOLEAN, CK_FIXEDPOINTTOINTEGRAL,
  CK_INTEGRALTOFIXEDPOINT, CK_FIXEDPOINTTOFLOATING, CK_FLOATINGTOFIXEDPOINT, CK_N
};
/* the builtins' argument rules */
enum { BA_NORMAL, BA_NONE, BA_RVALUE, BA_PROMOTE, BA_UAC, BA_FPCLASS };

struct cs_bind { unsigned char *p; long n; int ns; int level; void *v; struct cs_bind *nxt; };
struct cs_mark { long off; long line; unsigned char *f; long fl; };
struct cs_pdecl { unsigned char *name; long nlen; struct cs_ty *t; struct cs_ex *dx; };   /* dx: C++'s default argument, read where it is declared (Q12) */
struct cs_dinfo { unsigned char *name; long nlen; struct cs_pdecl *ps; long np; int fn; int kr; struct node *where; };
struct cs_spec {
  struct cs_ty *t; int sc; int istypedef; int inl; int noret; long long algn; int mode; int modebits;
  long long vec; int packed; int transparent; int thr; int defined_rec; int autotype;
  /* (T3c) the attributes the C layer takes */
  long long alnmax; int hasaln; int weak, ctor, err, pcs, used, ainl; long long ctorprio;
  int avx;                /* (F-21) 1 the code is for AVX, 2 for AVX-512: target ("avx"), #pragma GCC target */
  char *aliasee, *ifunc, *section, *cleanup, *asmlabel;
  int linkc;            /* C++: declared in extern "C" (cparse's leaf extern "C" among the specifiers) */
  int expl;             /* C++: explicit (a conversion operator's; Q7) */
  int cxxauto, cexpr;   /* C++ (Q17): auto (a type found from the value), constexpr */
  int virt, vspec;      /* C++ (M2 Q19): virtual; override (1) and final (2) after the parameters */
};

struct cs_lab { unsigned char *p; long n; long k; struct cs_lab *up; };   /* a __label__ in scope; or (labcount) how many of a name so far */
/* C++ (Q9, the user's "b, ::" of 2026-12-16): a namespace, by its full name (io::fmt; the global one's none), the one
   around it, inline. Its entities are named flat by their full names (io::put, io::Buf), bound under them at the unit's
   level; a namespace's name is bound (its kind 3) under its full name, an alias's under its own to what it stands for */
struct cs_nsp { unsigned char *full; long flen; struct cs_nsp *up; int inl; };
/* a using-directive: the namespace it names, the namespace its names are seen in as if declared there (the nearest
   around both it and the directive), the namespace it is in, its block's level (0: at a namespace's scope) */
struct cs_udir { struct cs_nsp *ns, *at, *in; int level; };
struct cs_cst {
  struct cs_lab *labels, *labcount;
  int target;
  int cxx;              /* the unit is C++ (c_is_cxx: a .ii; lane A-cxx) */
  int char_signed, lbytes, pbytes, ldbl, llalign, dalign, wchar_k, size_k, ptrdiff_k;
  long long maxalign;
  struct cs_ty *basic[TY_N];
  struct cs_ty *vptr, *cvptr, *va, *sizet, *ptrdifft, *intt;
  struct cs_buf out;
  struct cs_bind **tab;
  struct cs_bind **undo; long nundo, roomundo; int level;
  unsigned char *src; long srcn, skip;
  struct cs_mark *mk; long nmk;
  int dump;
  struct cs_decl *fn; struct cs_ty *fnret; struct node *fnnode;
  struct cs_ty *swcond[64]; int nsw;
  struct cs_ty *swraw[64];   /* (C++, Q14) a switch's value's type before its promotion */
  struct cs_buf tmp, lay;
  long errors;
  int exdepth, builtins, alone, inenum, tree, depth, tdepth, incount;
  struct cs_rec **recs; long nrecs, roomrecs;
  char *fname;
  /* (T3c) what the C layer reads */
  int keep, nodump;
  /* (C++, Q10) the prelude is read: a definition now is the unit's own */
  int preludeend;
  struct cs_top *top1, *toplast;
  struct cs_top *ext1, *extlast;      /* extern declarations in blocks: after the unit's own */
  struct cs_rec *allrec1, *allreclast;
  struct cs_rec *currec;
  struct cs_dl *dl1, *dllast;
  struct cs_bind *weakpending;
  void *cl;
  struct node *cur_specs;
  /* C++ (lane A-cxx): the class of the method being read, the class a declarator named (S::), its const */
  struct cs_rec *cls; struct node *dqual; int dconst;
  /* C++ (Q9): the global namespace, the one whose scope is read now, unnamed: inside an unnamed namespace (its names
     the unit's own, C's static), the using-directives seen now, the namespace a declarator's name was qualified by */
  struct cs_nsp *nsglob, *nsp; int unnamed;
  struct cs_udir *dirs; long ndirs, roomdirs;
  struct cs_nsp *dns, *dforce;
  /* C++ (Q15): the class whose members' access a value read now has (a static data member's value, read outside its class) */
  struct cs_rec *accls;
  /* C++ (Q17): the function read has auto for its result (fnauto), found from a return (fnded); cexok: a constant C++
     needs is evaluated now (an array's count, a case, a static_assert, a constexpr variable's value, if constexpr): a call
     of a constexpr function is evaluated by csema then */
  int fnauto, fnded, cexok;
  int avx, avxsp, avxstk[64];   /* (F-21) #pragma GCC target's mark now, push_options' before */
  /* C++ (M3 step 3): an instance is read (cx_ctx_in): the namespace's names it binds kept (perm), the undo's entries of
     before it (ctxbase); the name and definition cs_rec_spec reads the instance's class by (inst_tag, inst_spec) */
  int perm; long ctxbase; struct node *inst_tag, *inst_spec;
  /* (cx_def_one: a class template's member defined outside it read for the instance inst_defr, its parameters) */
  struct node *inst_defp; struct cs_rec *inst_defr;
};
static struct cs_cst *T;
/* one of two texts (a conditional of texts is not one ttpc takes) */
static char *cs_pick (int c, char *a, char *b) { if (c) return a; return b; }

static char *ckname[] = {
  "LValueToRValue", "IntegralCast", "FunctionToPointerDecay", "ArrayToPointerDecay", "NoOp", "BitCast",
  "IntegralToBoolean", "NullToPointer", "BuiltinFnToFnPtr", "PointerToIntegral", "IntegralToPointer", "ToVoid",
  "IntegralToFloating", "FloatingToIntegral", "FloatingCast", "FloatingToBoolean", "PointerToBoolean", "ToUnion",
  "VectorSplat", "IntegralRealToComplex", "FloatingRealToComplex", "FloatingComplexCast", "IntegralComplexCast",
  "FloatingComplexToReal", "IntegralComplexToReal", "FloatingComplexToBoolean", "IntegralComplexToBoolean",
  "FloatingComplexToIntegralComplex", "IntegralComplexToFloatingComplex", "NonAtomicToAtomic", "AtomicToNonAtomic",
  "LValueBitCast", "AddressSpaceConversion", "FixedPointCast", "FixedPointToBoolean", "FixedPointToIntegral",
  "IntegralToFixedPoint", "FixedPointToFloating", "FloatingToFixedPoint"
};
static char *tyname[] = {
  "void", "_Bool", "char", "signed char", "unsigned char", "short", "unsigned short", "int", "unsigned int", "long",
  "unsigned long", "long long", "unsigned long long", "__int128", "unsigned __int128", "_Float16", "__bf16", "__fp16",
  "float", "double", "long double", "__float128", "__ibm128",
  "short _Fract", "_Fract", "long _Fract", "short _Accum", "_Accum", "long _Accum",
  "unsigned short _Fract", "unsigned _Fract", "unsigned long _Fract", "unsigned short _Accum", "unsigned _Accum", "unsigned long _Accum",
  "_Sat short _Fract", "_Sat _Fract", "_Sat long _Fract", "_Sat short _Accum", "_Sat _Accum", "_Sat long _Accum",
  "_Sat unsigned short _Fract", "_Sat unsigned _Fract", "_Sat unsigned long _Fract", "_Sat unsigned short _Accum", "_Sat unsigned _Accum", "_Sat unsigned long _Accum"
};

/* ---- buffers ---- */
static void cs_b_room (struct cs_buf *b, long more)
{
  if (b->n + more > b->room) {
    long m = b->room * 2 + more + 256, i = 0;
    unsigned char *p = alloc (m);
    while (i < b->n) { p[i] = b->p[i]; i++; }
    b->p = p;
    b->room = m;
  }
}
static void cs_b_bytes (struct cs_buf *b, unsigned char *p, long n)
{
  long i = 0;
  cs_b_room (b, n);
  while (i < n) { b->p[b->n + i] = p[i]; i++; }
  b->n += n;
}
static void cs_b_str (struct cs_buf *b, char *s) { cs_b_bytes (b, (unsigned char *) s, cstrlen (s)); }
static void cs_b_byte (struct cs_buf *b, int c) { unsigned char x[1]; x[0] = c; cs_b_bytes (b, x, 1); }
static void cs_b_ull (struct cs_buf *b, unsigned long long v)
{
  unsigned char t[24];
  long n = 0;
  if (v == 0) t[n++] = '0';
  while (v != 0) { t[n++] = '0' + (int) (v % 10); v = v / 10; }
  while (n > 0) { n--; cs_b_byte (b, t[n]); }
}
static void cs_b_ll (struct cs_buf *b, long long v)
{
  if (v < 0) { cs_b_byte (b, '-'); cs_b_ull (b, (unsigned long long) 0 - (unsigned long long) v); }
  else cs_b_ull (b, (unsigned long long) v);
}
static void cs_b_init (struct cs_buf *b) { b->p = 0; b->n = 0; b->room = 0; }
static void cs_b_buf (struct cs_buf *b, struct cs_buf *c) { cs_b_bytes (b, c->p, c->n); }
static int cs_eqb (unsigned char *a, long an, unsigned char *b, long bn)
{
  long i = 0;
  if (an != bn) return 0;
  while (i < an) { if (a[i] != b[i]) return 0; i++; }
  return 1;
}
static int cs_is (struct node *n, char *s) { return n && same (n->text, n->len, s); }
static void cs_fail (char *what, struct node *n)
{
  err_str ("csema: ");
  err_str (what);
  if (n) { err_str (": "); err_bytes (n->text, n->len); }
  err_str ("\n");
  cp_exit (1);
}

/* ---- names in scopes ---- */
static long cs_hash (unsigned char *p, long n)
{
  long h = 5381, i = 0;
  while (i < n) { h = (h * 33 + p[i]) & 0xffff; i++; }
  return h;
}
static void cs_bind (unsigned char *p, long n, int ns, void *v)
{
  struct cs_bind *b = alloc (sizeof (struct cs_bind));
  long h = cs_hash (p, n);
  b->p = p; b->n = n; b->ns = ns; b->v = v; b->level = T->level;
  b->nxt = T->tab[h];
  T->tab[h] = b;
  /* (C++, M3 step 3: an instance's names, read at a namespace's scope from inside a block, stay after the block) */
  if (T->perm && T->level == 0) return;
  if (T->nundo == T->roomundo) {
    long m = T->roomundo * 2 + 256, i = 0;
    struct cs_bind **u = alloc (m * sizeof (struct cs_bind *));
    while (i < T->nundo) { u[i] = T->undo[i]; i++; }
    T->undo = u;
    T->roomundo = m;
  }
  T->undo[T->nundo++] = b;
}
static struct cs_bind *cs_lookup_b (unsigned char *p, long n, int ns)
{
  struct cs_bind *b = T->tab[cs_hash (p, n)];
  while (b) { if (b->ns == ns && cs_eqb (b->p, b->n, p, n)) return b; b = b->nxt; }
  return 0;
}
static void *cs_lookup (unsigned char *p, long n, int ns) { struct cs_bind *b = cs_lookup_b (p, n, ns); return b ? b->v : 0; }
static long cs_scope_in (void) { T->level++; return T->nundo; }
/* GNU's __label__: a label of its block, numbered among the function's of its name (a label in ff is the function's) */
static int cs_lab_is (struct cs_lab *l, unsigned char *p, long n)
{
  long i = 0;
  if (l->n != n) return 0;
  while (i < n) { if (l->p[i] != p[i]) return 0; i++; }
  return 1;
}
static void cs_label_decl (unsigned char *p, long n)
{
  struct cs_lab *c = T->labcount, *l = alloc (sizeof (struct cs_lab));
  while (c && !cs_lab_is (c, p, n)) c = c->up;
  if (!c) { c = alloc (sizeof (struct cs_lab)); c->p = p; c->n = n; c->up = T->labcount; T->labcount = c; }
  c->k++;
  l->p = p; l->n = n; l->k = c->k; l->up = T->labels;
  T->labels = l;
}
/* its number where one is in scope, or 0 */
static long cs_label_k (unsigned char *p, long n)
{
  struct cs_lab *l = T->labels;
  while (l && !cs_lab_is (l, p, n)) l = l->up;
  return l ? l->k : 0;
}
static void cs_scope_out (long mark)
{
  while (T->nundo > mark) {
    struct cs_bind *b = T->undo[--T->nundo];
    long h = cs_hash (b->p, b->n);
    T->tab[h] = b->nxt;
  }
  /* (C++: a block's using-directives end with it) */
  while (T->ndirs && T->dirs[T->ndirs - 1].level >= T->level) T->ndirs--;
  T->level--;
}
/* ---- C++'s namespaces (Q9) ---- */
/* the name p in the namespace s: s's full name, ::, p (p itself in the global namespace); in a buffer of its own */
static unsigned char *cs_nscat (struct cs_nsp *s, unsigned char *p, long n, long *len)
{
  unsigned char *b;
  long i = 0, j = 0;
  if (!s || !s->full) { *len = n; return p; }
  *len = s->flen + 2 + n;
  b = alloc (*len + 1);
  while (i < s->flen) { b[i] = s->full[i]; i++; }
  b[i++] = ':';
  b[i++] = ':';
  while (j < n) { b[i++] = p[j]; j++; }
  b[i] = 0;
  return b;
}
/* the binding of p at the unit's level (a namespace's scope), none of a block's */
static struct cs_bind *cs_lookup_top (unsigned char *p, long n, int ns)
{
  struct cs_bind *b = T->tab[cs_hash (p, n)];
  while (b) { if (b->ns == ns && b->level == 0 && cs_eqb (b->p, b->n, p, n)) return b; b = b->nxt; }
  return 0;
}
/* p in the namespace s, as a binding at the unit's level */
static struct cs_bind *cs_lookup_in (struct cs_nsp *s, unsigned char *p, long n, int ns)
{
  long l;
  unsigned char *q = cs_nscat (s, p, n, &l);
  return cs_lookup_top (q, l, ns);
}
/* 1 if the namespace a is b or inside it */
static int cs_ns_within (struct cs_nsp *a, struct cs_nsp *b)
{
  while (a) { if (a == b) return 1; a = a->up; }
  return 0;
}
static int cs_chain_has (void *head, void *d);
static int cs_is_fnbind (struct cs_bind *b);
static int cs_same_ty (struct cs_ty *a, struct cs_ty *b);
static struct cs_decl *cs_merge_fns (struct cs_decl *h, struct cs_decl *d);
/* x, the binding found in the namespace s (or 0), and what the using-directives seen now show of p there: one of them,
   or the one that has the other's functions; two others are an ambiguity */
static struct cs_bind *cs_ndir (struct cs_bind *x, unsigned char *p, long n, int ns, struct cs_nsp *s)
{
  long i = 0;
  while (i < T->ndirs) {
    struct cs_udir *u = &T->dirs[i];
    if (u->at == s && (u->level > 0 || cs_ns_within (T->nsp, u->in))) {
      struct cs_bind *y = cs_lookup_in (u->ns, p, n, ns);
      if (y && (!x || x->v == y->v)) x = y;
      else if (y && cs_is_fnbind (x) && cs_is_fnbind (y) && cs_chain_has (y->v, x->v)) x = y;
      else if (y && cs_is_fnbind (x) && cs_is_fnbind (y) && cs_chain_has (x->v, y->v)) ;
      else if (y && cs_is_fnbind (x) && cs_is_fnbind (y)) {
        /* (functions of two namespaces: one set of overloads, the call picks one, or is ambiguous) */
        struct cs_bind *m = alloc (sizeof (struct cs_bind));
        *m = *x;
        m->v = cs_merge_fns (x->v, y->v);
        x = m;
      }
      /* (two typedefs of one type: one type, std::size_t and size_t) */
      else if (y && ns == 0 && ((struct cs_decl *) x->v)->k == DK_TYPEDEF && ((struct cs_decl *) y->v)->k == DK_TYPEDEF
               && cs_same_ty (((struct cs_decl *) x->v)->t, ((struct cs_decl *) y->v)->t)) ;
      else if (y) cs_fail ("a name that is ambiguous: a using-directive's namespace has it, and another declaration", nd_text (p, n));
    }
    i++;
  }
  return x;
}
/* C++ (Q16): the name p of the class r, its full name r's and its own (List::Node), in a buffer of its own */
static unsigned char *cs_clscat (struct cs_rec *r, unsigned char *p, long n, long *len)
{
  struct cs_nsp f;
  f.full = r->tag; f.flen = r->tlen; f.up = 0; f.inl = 0;
  return cs_nscat (&f, p, n, len);
}
/* C++ (Q16): p (its kind ns) as a name of the class r or of a class r is nested in, innermost first: a nested type (ns 1),
   a member type or an enumerator (ns 0), each bound by its full name; 0 if none */
static struct cs_bind *cs_cls_look (struct cs_rec *r, unsigned char *p, long n, int ns)
{
  while (r && r->tag) {
    if (r->hasnest) {
      long l;
      unsigned char *q = cs_clscat (r, p, n, &l);
      struct cs_bind *b = cs_lookup_b (q, l, ns);
      if (b && (ns == 1 || (b->v && (((struct cs_decl *) b->v)->k == DK_TYPEDEF || ((struct cs_decl *) b->v)->k == DK_ENUMC)))) return b;
    }
    r = r->outer;
  }
  return 0;
}
/* C++: the binding a name p means where it is used (an unqualified name): a block's, then (Q16) the class's whose body
   or member is read and each one it is nested in, then the namespace's whose scope is read and each one around it, each
   with what the using-directives show there; C's: the newest */
static struct cs_bind *cs_nlook_b (unsigned char *p, long n, int ns)
{
  struct cs_bind *b = cs_lookup_b (p, n, ns);
  struct cs_nsp *s;
  if (T->cxx && (T->currec || T->cls)) {
    struct cs_bind *x = cs_cls_look (T->currec, p, n, ns);
    if (!x && T->cls != T->currec) x = cs_cls_look (T->cls, p, n, ns);
    if (x && !(b && b->level > x->level)) return x;
  }
  if (!T->cxx || !T->nsp || (!T->nsp->full && !T->ndirs)) return b;
  if (b && b->level > 0) return b;
  s = T->nsp;
  while (s) {
    struct cs_bind *x = s->full ? cs_lookup_in (s, p, n, ns) : b;
    if (T->ndirs) x = cs_ndir (x, p, n, ns, s);
    if (x) return x;
    s = s->up;
  }
  return 0;
}
static void *cs_nlook (unsigned char *p, long n, int ns) { struct cs_bind *b = cs_nlook_b (p, n, ns); return b ? b->v : 0; }
/* the namespace a name nm means where it is used (a namespace's or an alias's name), 0 if none */
static struct cs_nsp *cs_ns_find (struct node *nm)
{
  struct cs_bind *b = cs_lookup_b (nm->text, nm->len, 3);
  struct cs_nsp *s = T->nsp;
  if (b && b->level > 0) return b->v;
  while (s) {
    struct cs_bind *x = cs_lookup_in (s, nm->text, nm->len, 3);
    if (x) return x->v;
    s = s->up;
  }
  return 0;
}
/* C++ (Q16): the parts i .. e - 1 of the qualified name q after the class *r: each a type nested in the one before
   (List::Node::Part), *r the last; a nested type that is not public named where its class's members are not: g++'s stop */
static void cx_acc_type (struct cs_rec *r, struct node *where);
struct cs_nsp;
static struct cs_rec *cx_inst_rec (struct node *a, struct cs_nsp *x);
static void cs_notyet (char *what, struct node *n);
static void cs_qual_nested (struct node *q, long i, long e, struct cs_rec **r)
{
  while (i < e) {
    long l;
    unsigned char *f;
    struct cs_bind *b;
    if ((*r)->k == TY_ENUM) cs_fail ("a qualified name's part after an enum's name", q->kids[i]);
    if (cs_is (q->kids[i], "<>")) cs_notyet ("a class template's member class (Box<int>::Part)", q->kids[i]);
    f = cs_clscat (*r, q->kids[i]->text, q->kids[i]->len, &l);
    b = cs_lookup_b (f, l, 1);
    if (!b) cs_fail ("a qualified name's part that is no type of its class", q->kids[i]);
    *r = b->v;
    cx_acc_type (*r, q);
    i++;
  }
}
/* the namespaces and the class a qualified name's parts before its last name (cparse's node ::): *s the namespace
   (the global one where none), *r the class after it (a class's member: S::get), 0 if none */
static void cs_qual_split (struct node *q, struct cs_nsp **s, struct cs_rec **r)
{
  long i = 1, e = q->count - 1;
  struct cs_nsp *x;
  *r = 0;
  if (q->kids[0]->count == 0 && cs_is (q->kids[0], "::")) x = T->nsglob;
  /* (C++, M3 step 3: a template's instance, Box<int>::count) */
  else if (T->cxx && cs_is (q->kids[0], "<>")) { *s = T->nsglob; *r = cx_inst_rec (q->kids[0], 0); cs_qual_nested (q, 1, e, r); return; }
  else {
    x = cs_ns_find (q->kids[0]);
    if (!x) {
      /* (a class: S::name) */
      *s = T->nsglob;
      *r = cs_nlook (q->kids[0]->text, q->kids[0]->len, 1);
      if (!*r) cs_fail ("a qualified name's part that is no namespace and no class", q->kids[0]);
      cs_qual_nested (q, 1, e, r);
      return;
    }
  }
  while (i < e) {
    struct cs_bind *b;
    if (T->cxx && cs_is (q->kids[i], "<>")) { *r = cx_inst_rec (q->kids[i], x); cs_qual_nested (q, i + 1, e, r); break; }
    b = cs_lookup_in (x, q->kids[i]->text, q->kids[i]->len, 3);
    if (!b) {
      struct cs_bind *c = cs_lookup_in (x, q->kids[i]->text, q->kids[i]->len, 1);
      if (!c) cs_fail ("a qualified name's part that is no namespace and no class", q->kids[i]);
      *r = c->v;
      cs_qual_nested (q, i + 1, e, r);
      break;
    }
    x = b->v;
    i++;
  }
  *s = x;
}
static void cx_acc_decl (struct cs_decl *d, struct node *where);
/* the binding of the qualified name q (its kind ns): in the namespace its parts name; 0 if none */
static struct cs_bind *cs_qlook_b (struct node *q, int ns)
{
  struct cs_nsp *s;
  struct cs_rec *r;
  struct node *nm = q->kids[q->count - 1];
  cs_qual_split (q, &s, &r);
  if (r) {
    /* (Q16: a class's nested type, member type or enumerator, List::Node, List::size_type, List::big: its full name) */
    long l;
    unsigned char *f = cs_clscat (r, nm->text, nm->len, &l);
    struct cs_bind *b = cs_lookup_b (f, l, ns);
    if (b && ns == 1) cx_acc_type (b->v, q);
    if (b && ns == 0 && b->v) cx_acc_decl (b->v, q);
    return b;
  }
  return cs_lookup_in (s, nm->text, nm->len, ns);
}
/* the namespace a namespace's name means (a leaf, or the node :: of a qualified one) */
static struct cs_nsp *cs_ns_named (struct node *q)
{
  struct cs_nsp *s;
  struct cs_rec *r;
  struct cs_bind *b;
  if (q->count == 0) s = cs_ns_find (q);
  else {
    cs_qual_split (q, &s, &r);
    if (r) cs_fail ("a namespace's name that is a class's", q);
    b = cs_lookup_in (s, q->kids[q->count - 1]->text, q->kids[q->count - 1]->len, 3);
    s = b ? b->v : 0;
  }
  if (!s) cs_fail ("not a namespace's name", q);
  return s;
}
static int cs_is_fnbind (struct cs_bind *b) { return b && b->ns == 0 && b->v && ((struct cs_decl *) b->v)->k == DK_FUNC; }
/* 1 if the functions of head (it, its prev, ...) have d (itself, or a using-declaration's of it) */
static int cs_chain_has (void *head, void *d)
{
  struct cs_decl *x = head, *t = d;
  if (t->ualias) t = t->ualias;
  while (x) { if (x == t || x->ualias == t) return 1; x = x->prev; }
  return 0;
}
/* d (of kind ns) bound under p too, at the unit's level: a using-declaration's name, an inline namespace's names in the
   namespace around it. A function's joins the functions of that name there: one set of overloads, d's in front as
   declarations of their own (ualias: the function each one is) */
/* the functions of h (it, its prev, ...) and in front of them d's that h has not, each as a declaration of its own whose
   ualias is the function it is */
static struct cs_decl *cs_merge_fns (struct cs_decl *h, struct cs_decl *d)
{
  struct cs_decl *x = d, *fs[256];
  long nf = 0;
  while (x) {
    if (x->k == DK_FUNC && !cs_chain_has (h, x)) { if (nf == 256) cs_fail ("not yet: more than 256 overloads of one name", 0); fs[nf++] = x; }
    x = x->prev;
  }
  while (nf > 0) {
    struct cs_decl *c = alloc (sizeof (struct cs_decl)), *f = fs[--nf];
    *c = *f;
    c->ualias = f->ualias ? f->ualias : f;
    c->prev = h;
    h = c;
  }
  return h;
}
static void cs_bind_also (unsigned char *p, long n, int ns, void *v)
{
  struct cs_bind *b = cs_lookup_top (p, n, ns);
  struct cs_decl *d = v;
  if (ns != 0 || !b || d->k != DK_FUNC || !cs_is_fnbind (b) || cs_chain_has (d, b->v)) { cs_bind (p, n, ns, v); return; }
  if (cs_chain_has (b->v, d)) return;
  cs_bind (p, n, ns, cs_merge_fns (b->v, d));
}
/* a declaration's name (its own, own) at the scope of the namespace read now, or of the one its declarator named
   (T->dns): its full name (C's linkage: its own, clink), and bound as that, its namespace's full name and its own, and
   in the namespaces an inline one is in; at a block's or a class's scope, or in C, its own */
static unsigned char *cs_ns_decl (unsigned char *own, long on, long *len)
{
  struct cs_nsp *s = T->dforce ? T->dforce : T->dns ? T->dns : T->nsp;
  if (!T->cxx || !s || !s->full) { *len = on; return own; }
  return cs_nscat (s, own, on, len);
}
/* a tag declared at the scope of the namespace read now: its full name (io::Buf) as a leaf; another, the tag */
static struct node *cs_ns_tag (struct node *tag)
{
  long l;
  unsigned char *q;
  /* (C++, Q16: a type declared in a class is named by its class's full name and its own, List::Node) */
  if (T->cxx && T->currec && T->currec->tag) {
    q = cs_clscat (T->currec, tag->text, tag->len, &l);
    return nd_text (q, l);
  }
  if (!T->cxx || T->level != 0 || T->currec || !T->nsp || !T->nsp->full) return tag;
  q = cs_nscat (T->nsp, tag->text, tag->len, &l);
  return nd_text (q, l);
}
static void cs_ns_also (unsigned char *own, long on, int ns, void *v)
{
  struct cs_nsp *s = T->dns ? T->dns : T->nsp;
  long l;
  unsigned char *q;
  if (!T->cxx || !s) return;
  while (s->inl && s->up) {
    s = s->up;
    q = cs_nscat (s, own, on, &l);
    cs_bind_also (q, l, ns, v);
  }
}

/* ---- types ---- */
static struct cs_ty *cs_ty_new (int k) { struct cs_ty *t = alloc (sizeof (struct cs_ty)); t->k = k; return t; }
static struct cs_ty *cs_ty_copy (struct cs_ty *t)
{
  struct cs_ty *c = alloc (sizeof (struct cs_ty));
  c->k = t->k; c->q = t->q; c->to = t->to; c->n = t->n; c->rec = t->rec; c->ps = t->ps; c->np = t->np;
  c->var = t->var; c->proto = t->proto; c->noret = t->noret; c->name = t->name; c->nlen = t->nlen; c->algn = t->algn; c->pq = t->pq; c->count = t->count; c->countx = t->countx;
  c->ref = t->ref; c->isauto = t->isauto;
  return c;
}
static int cs_sugar (struct cs_ty *t) { return t->k == TY_TYPEDEF || t->k == TY_TYPEOF; }
static struct cs_ty *cs_qual (struct cs_ty *t, int q);
static struct cs_ty *cs_canon (struct cs_ty *t)
{
  int q = 0;
  while (cs_sugar (t)) { q |= t->q; t = t->to; }
  return q ? cs_qual (t, q) : t;
}
static struct cs_ty *cs_qual (struct cs_ty *t, int q)
{
  struct cs_ty *c;
  if (!q) return t;
  if (t->k == TY_FUNC) return t;
  if (t->k == TY_ARRAY) { c = cs_ty_copy (t); c->to = cs_qual (t->to, q); return c; }
  if (cs_sugar (t) && cs_canon (t)->k == TY_ARRAY) return cs_qual (cs_canon (t), q);
  if ((t->q | q) == t->q) return t;
  c = cs_ty_copy (t);
  c->q |= q;
  return c;
}
/* the qualifiers, through sugar; an array's are its element's */
static int cs_quals (struct cs_ty *t)
{
  int q = 0;
  for (;;) {
    q |= t->q;
    if (cs_sugar (t) || t->k == TY_ARRAY) t = t->to; else return q;
  }
}
static struct cs_ty *cs_unqual (struct cs_ty *t)
{
  struct cs_ty *c;
  if (t->k == TY_ARRAY) return t;
  if (!cs_quals (t)) return t;
  if (cs_sugar (t) && cs_quals (t->to)) t = cs_canon (t);
  if (t->k == TY_ARRAY) return t;
  c = cs_ty_copy (t);
  c->q = 0;
  return c;
}
static struct cs_ty *cs_basic (int k) { return T->basic[k]; }
static struct cs_ty *cs_ptr_to (struct cs_ty *t) { struct cs_ty *p = cs_ty_new (TY_PTR); p->to = t; return p; }
static struct cs_ty *cs_array_of (struct cs_ty *t, long long n) { struct cs_ty *a = cs_ty_new (TY_ARRAY); a->to = t; a->n = n; return a; }
static int cs_kind (struct cs_ty *t) { return cs_canon (t)->k; }
static int cs_k_int (int k) { return (k >= TY_BOOL && k <= TY_UINT128) || k == TY_ENUM || k == TY_BITINT || k == TY_UBITINT; }
static int cs_is_int (struct cs_ty *t) { return cs_k_int (cs_kind (t)); }
static int cs_is_flt (struct cs_ty *t) { int k = cs_kind (t); return k >= TY_FLOAT16 && k <= TY_IBM128; }
static int cs_is_complex (struct cs_ty *t) { return cs_kind (t) == TY_COMPLEX; }
/* fixed point: its code (TY_FX0 + code), its scale (fraction bits, clang's: unsigned one more) */
static int cs_k_fix (int k) { return k >= TY_FX0 && k <= TY_FXLAST; }
static int cs_is_fix (struct cs_ty *t) { return cs_k_fix (cs_kind (t)); }
static int cs_fix_code (struct cs_ty *t) { return cs_kind (t) - TY_FX0; }
static int cs_fix_uns (struct cs_ty *t) { return cs_fix_code (t) % 12 >= 6; }
static int cs_fix_sat (struct cs_ty *t) { return cs_fix_code (t) >= 12; }
static int cs_fix_rank (struct cs_ty *t) { return cs_fix_code (t) % 6 + 1; }
static int cs_fix_scale (struct cs_ty *t) { int c = cs_fix_code (t) % 3; return (c == 0 ? 7 : c == 1 ? 15 : 31) + cs_fix_uns (t); }
/* the type with another code (a corresponding signed or saturating type: clang's builtin, no typedef) */
static struct cs_ty *cs_fix_ty (int code) { return cs_basic (TY_FX0 + code); }
static int cs_is_arith (struct cs_ty *t) { return cs_is_int (t) || cs_is_flt (t) || cs_is_complex (t) || cs_is_fix (t); }
static int cs_is_ptr (struct cs_ty *t) { return cs_kind (t) == TY_PTR; }
static int cs_is_scalar (struct cs_ty *t) { return cs_is_arith (t) || cs_is_ptr (t); }
static int cs_is_rec (struct cs_ty *t) { int k = cs_kind (t); return k == TY_STRUCT || k == TY_UNION; }
static int cs_is_void (struct cs_ty *t) { return cs_kind (t) == TY_VOID; }
static struct cs_ty *cs_enum_int (struct cs_ty *t)
{
  t = cs_canon (t);
  if (t->k == TY_ENUM) return t->rec->intty ? t->rec->intty : cs_basic (TY_UINT);
  return t;
}
static int cs_is_signed (struct cs_ty *t)
{
  int k = cs_canon (cs_enum_int (t))->k;
  if (k == TY_CHAR) return T->char_signed;
  return k == TY_SCHAR || k == TY_SHORT || k == TY_INT || k == TY_LONG || k == TY_LLONG || k == TY_INT128 || k == TY_BITINT;
}
static int cs_rank (struct cs_ty *t)
{
  int k = cs_canon (cs_enum_int (t))->k;
  if (k == TY_BOOL) return 1;
  if (k <= TY_UCHAR) return 2;
  if (k <= TY_USHORT) return 3;
  if (k <= TY_UINT) return 4;
  if (k <= TY_ULONG) return 5;
  if (k <= TY_ULLONG) return 6;
  return 7;
}
static struct cs_ty *cs_to_unsigned (struct cs_ty *t)
{
  int k = cs_canon (cs_enum_int (t))->k;
  if (k == TY_CHAR || k == TY_SCHAR) return cs_basic (TY_UCHAR);
  if (k == TY_SHORT || k == TY_INT || k == TY_LONG || k == TY_LLONG || k == TY_INT128) return cs_basic (k + 1);
  return cs_canon (cs_enum_int (t));
}
static long long cs_ty_size (struct cs_ty *t);
static long long cs_ty_align (struct cs_ty *t);
static long long cs_int_bits (struct cs_ty *t) { if (cs_kind (t) == TY_BOOL) return 1; return cs_ty_size (cs_enum_int (t)) * 8; }

/* the same type, canonically (qualifiers too) */
static int cs_same_ty (struct cs_ty *a, struct cs_ty *b);
static int cs_same_params (struct cs_ty *a, struct cs_ty *b)
{
  long i = 0;
  if (a->np != b->np || a->var != b->var || a->proto != b->proto || a->noret != b->noret) return 0;
  while (i < a->np) { if (!cs_same_ty (cs_unqual (a->ps[i]), cs_unqual (b->ps[i]))) return 0; i++; }
  return 1;
}
static int cs_same_ty (struct cs_ty *a, struct cs_ty *b)
{
  a = cs_canon (a);
  b = cs_canon (b);
  if (a == b) return 1;
  if (a->k != b->k || a->q != b->q) return 0;
  if (a->k == TY_PTR && a->ref != b->ref) return 0;
  if (a->k == TY_PTR || a->k == TY_COMPLEX || a->k == TY_ATOMIC) return cs_same_ty (a->to, b->to);
  if (a->k == TY_ARRAY) return a->n == b->n && cs_same_ty (a->to, b->to);
  if (a->k == TY_VECTOR) return a->n == b->n && cs_same_ty (a->to, b->to);
  if (a->k == TY_FUNC) return cs_same_ty (cs_unqual (a->to), cs_unqual (b->to)) && cs_same_params (a, b);
  if (a->k == TY_STRUCT || a->k == TY_UNION || a->k == TY_ENUM) return a->rec == b->rec;
  if (a->k == TY_BITINT || a->k == TY_UBITINT) return a->n == b->n;
  return 1;
}
/* compatible types (C's 6.2.7), for merging and pointer checks */
static int cs_compatible (struct cs_ty *a, struct cs_ty *b)
{
  a = cs_canon (a);
  b = cs_canon (b);
  if (a == b) return 1;
  if (a->q != b->q) return 0;
  if (a->k == TY_ENUM && cs_k_int (b->k) && b->k != TY_ENUM) return cs_same_ty (cs_enum_int (a), b);
  if (b->k == TY_ENUM && cs_k_int (a->k) && a->k != TY_ENUM) return cs_same_ty (cs_enum_int (b), a);
  if (a->k != b->k) return 0;
  if (a->k == TY_PTR && a->ref != b->ref) return 0;
  if (a->k == TY_PTR || a->k == TY_COMPLEX || a->k == TY_ATOMIC) return cs_compatible (a->to, b->to);
  if (a->k == TY_ARRAY) return (a->n < 0 || b->n < 0 || a->n == b->n) && cs_compatible (a->to, b->to);
  if (a->k == TY_FUNC) {
    long i = 0;
    if (!cs_compatible (cs_unqual (a->to), cs_unqual (b->to))) return 0;
    if (!a->proto || !b->proto) return 1;
    if (a->np != b->np || a->var != b->var) return 0;
    while (i < a->np) { if (!cs_compatible (cs_unqual (a->ps[i]), cs_unqual (b->ps[i]))) return 0; i++; }
    return 1;
  }
  return cs_same_ty (a, b);
}
/* the composite of two compatible types (clang's mergeTypes) */
static struct cs_ty *cs_composite (struct cs_ty *a, struct cs_ty *b)
{
  struct cs_ty *ca = cs_canon (a), *cb = cs_canon (b), *r;
  if (ca->k == TY_ARRAY && cb->k == TY_ARRAY) {
    if (ca->n < 0 && cb->n >= 0) return b;
    if (cb->n < 0 && ca->n >= 0) return a;
    return a;
  }
  if (ca->k == TY_FUNC && cb->k == TY_FUNC) {
    if (!ca->proto && cb->proto) { r = cs_ty_copy (cb); r->to = ca->to; r->noret = ca->noret || cb->noret; return r; }
    if (ca->noret != cb->noret && (ca->noret || cb->noret)) { r = cs_ty_copy (a == ca ? ca : ca); r->noret = 1; return r; }
    return a;
  }
  if (ca->k == TY_PTR && cb->k == TY_PTR) {
    struct cs_ty *m = cs_composite (ca->to, cb->to);
    if (m == ca->to) return a;
    r = cs_ty_copy (ca);
    r->to = m;
    return r;
  }
  return a;
}

/* ---- the target ---- */
static void cs_target_init (int t)
{
  long i = 0;
  T->target = t;
  while (i < TY_N) { T->basic[i] = cs_ty_new (i); i++; }
  T->char_signed = t == 1;
  T->lbytes = t == 3 ? 4 : 8;
  T->pbytes = T->lbytes;
  T->ldbl = t == 1 ? 1 : t == 3 ? 2 : 0;
  T->llalign = 8;
  T->dalign = 8;
  T->wchar_k = t == 2 || t == 3 ? TY_UINT : TY_INT;
  T->size_k = t == 3 ? TY_UINT : TY_ULONG;
  T->ptrdiff_k = t == 3 ? TY_INT : TY_LONG;
  T->maxalign = t == 3 ? 8 : 16;
  T->vptr = cs_ptr_to (cs_basic (TY_VOID));
  T->cvptr = cs_ptr_to (cs_qual (cs_basic (TY_VOID), Q_CONST));
  T->sizet = cs_basic (T->size_k);
  T->ptrdifft = cs_basic (T->ptrdiff_k);
  T->intt = cs_basic (TY_INT);
}
static long long cs_basic_size (int k)
{
  if (k == TY_VOID || k == TY_BOOL || k <= TY_UCHAR) return 1;
  if (k <= TY_USHORT) return 2;
  if (k <= TY_UINT) return 4;
  if (k <= TY_ULONG) return T->lbytes;
  if (k <= TY_ULLONG) return 8;
  if (k <= TY_UINT128) return 16;
  if (k <= TY_HALF) return 2;
  if (k >= TY_FX0 && k <= TY_FXLAST) { int c = (k - TY_FX0) % 6; return c == 0 ? 1 : c == 1 || c == 3 ? 2 : c == 2 || c == 4 ? 4 : 8; }
  if (k == TY_FLOAT) return 4;
  if (k == TY_DOUBLE) return 8;
  if (k == TY_LDOUBLE) return T->ldbl == 2 ? 8 : 16;
  return 16;
}
static long long cs_basic_align (int k)
{
  if (k == TY_LLONG || k == TY_ULLONG) return T->llalign;
  if (k == TY_DOUBLE) return T->dalign;
  return cs_basic_size (k);
}
static void cs_layout (struct cs_rec *r);
static long long cs_ty_size (struct cs_ty *t)
{
  t = cs_canon (t);
  if (t->k < TY_COMPLEX) return cs_basic_size (t->k);
  if (t->k == TY_COMPLEX) return 2 * cs_ty_size (t->to);
  if (t->k == TY_PTR) return T->pbytes;
  if (t->k == TY_ARRAY) return t->n < 0 ? 0 : t->n * cs_ty_size (t->to);
  if (t->k == TY_FUNC) return 1;
  if (t->k == TY_STRUCT || t->k == TY_UNION) { cs_layout (t->rec); return t->rec->bytes; }
  if (t->k == TY_ENUM) return cs_ty_size (cs_enum_int (t));
  if (t->k == TY_VECTOR) return t->n;
  if (t->k == TY_ATOMIC) {
    long long s = cs_ty_size (t->to), p = 1;
    while (p < s) p *= 2;
    return p <= 16 ? p : s;
  }
  if (t->k == TY_BITINT || t->k == TY_UBITINT) { long long b = (t->n + 7) / 8, p = 1; while (p < b && p < 8) p *= 2; return p >= 8 ? (b + 7) / 8 * 8 : p; }
  return 1;
}
static long long cs_ty_align (struct cs_ty *t)
{
  while (cs_sugar (t)) { if (t->k == TY_TYPEDEF && t->algn) return t->algn; t = t->to; }
  if (t->k < TY_COMPLEX) return cs_basic_align (t->k);
  if (t->k == TY_COMPLEX) return cs_ty_align (t->to);
  if (t->k == TY_PTR) return T->pbytes;
  if (t->k == TY_ARRAY) return cs_ty_align (t->to);
  if (t->k == TY_FUNC) return 1;
  if (t->k == TY_STRUCT || t->k == TY_UNION) { cs_layout (t->rec); return t->rec->isal; }
  if (t->k == TY_ENUM) return cs_ty_align (cs_enum_int (t));
  if (t->k == TY_VECTOR) { long long a = 1; while (a < t->n) a *= 2; return a > 16 ? 16 : a; }
  if (t->k == TY_ATOMIC) { long long s = cs_ty_size (t); return s <= 16 && s > cs_ty_align (t->to) ? s : cs_ty_align (t->to); }
  if (t->k == TY_BITINT || t->k == TY_UBITINT) { long long s = cs_ty_size (t); return s > 8 ? 8 : s; }
  return 1;
}

/* ---- places: an anonymous record's (FILE:LINE:COL of its keyword, as the line markers give it) ---- */
static void cs_markers (void)
{
  unsigned char *s = T->src;
  long i = T->skip, n = T->srcn, room = 1024;
  T->mk = alloc (room * sizeof (struct cs_mark));
  while (i < n) {
    if (s[i] == '#' && (i == 0 || s[i - 1] == '\n')) {
      long j = i + 1, line = 0, f, e;
      while (j < n && s[j] == ' ') j++;
      if (j < n && s[j] >= '0' && s[j] <= '9') {
        while (j < n && s[j] >= '0' && s[j] <= '9') { line = line * 10 + (s[j] - '0'); j++; }
        while (j < n && s[j] == ' ') j++;
        if (j < n && s[j] == '"') {
          f = j + 1;
          e = f;
          while (e < n && s[e] != '"') { if (s[e] == '\\') e++; e++; }
          while (j < n && s[j] != '\n') j++;
          if (T->nmk == room) {
            struct cs_mark *m = alloc (room * 2 * sizeof (struct cs_mark));
            long k = 0;
            while (k < T->nmk) { m[k] = T->mk[k]; k++; }
            T->mk = m;
            room *= 2;
          }
          T->mk[T->nmk].off = j + 1;
          T->mk[T->nmk].line = line;
          T->mk[T->nmk].f = s + f;
          T->mk[T->nmk].fl = e - f;
          T->nmk++;
          i = j;
          continue;
        }
      }
    }
    i++;
  }
}
static void cs_place (struct cs_buf *b, unsigned char *p)
{
  long off = p - T->src, lo = 0, hi = T->nmk - 1, m = -1, i, line, ls;
  while (lo <= hi) { long mid = (lo + hi) / 2; if (T->mk[mid].off <= off) { m = mid; lo = mid + 1; } else hi = mid - 1; }
  if (m < 0) { line = 1; i = T->skip; } else { line = T->mk[m].line; i = T->mk[m].off; }
  ls = i;
  while (i < off) { if (T->src[i] == '\n') { line++; ls = i + 1; } i++; }
  if (m < 0) cs_b_str (b, T->fname); else cs_b_bytes (b, T->mk[m].f, T->mk[m].fl);
  cs_b_byte (b, ':');
  cs_b_ll (b, line);
  cs_b_byte (b, ':');
  cs_b_ll (b, off - ls + 1);
}

/* ---- printing types: canonical as clang spells them (sugar 1: typedef names kept) ---- */
/* C++ (M3 step 2): a clean stop at n's place, for what cparse reads and csema does not make yet */
/* (where n begins in the unit: its mark, or its first token's) */
static unsigned char *cs_src_of (struct node *n)
{
  long o = c_off_of (n), i = 0;
  if (o) return T->src + o - 1;
  if (!n->count && n->text >= T->src && n->text < T->src + T->srcn) return n->text;
  while (i < n->count) { unsigned char *p = cs_src_of (n->kids[i]); if (p) return p; i++; }
  return 0;
}
static void cs_notyet (char *what, struct node *n)
{
  struct cs_buf b;
  unsigned char *p = cs_src_of (n);
  cs_b_init (&b);
  if (p) { cs_place (&b, p); cs_b_str (&b, ": "); }
  err_str ("csema: ");
  err_bytes (b.p, b.n);
  err_str ("not yet: ");
  err_str (what);
  err_str ("\n");
  cp_exit (1);
}
static int cs_pre (struct node *n, char *w) { long k = cstrlen (w); return n->len >= k && same (n->text, k, w); }
/* (the names of the templates read so far, any namespace's or class's: a use of one is an instance, not yet) */
static struct node **cs_tnames;
static long cs_ntn, cs_roomtn;
static void cs_tname_add (struct node *n)
{
  if (!n || n->count) return;
  if (cs_ntn == cs_roomtn) {
    long m = cs_roomtn * 2 + 64, i = 0;
    struct node **u = alloc (m * sizeof (struct node *));
    while (i < cs_ntn) { u[i] = cs_tnames[i]; i++; }
    cs_tnames = u;
    cs_roomtn = m;
  }
  cs_tnames[cs_ntn++] = n;
}
/* (a name csema does not find: a template's, not yet) */
static void cs_tname_stop (struct node *n)
{
  long i = 0;
  if (T->cxx && n && !n->count) while (i < cs_ntn) { if (cs_eqb (cs_tnames[i]->text, cs_tnames[i]->len, n->text, n->len)) cs_notyet ("a function template's instance (M3's step 4)", n); i++; }
}
static void cs_unknown (char *what, struct node *n) { cs_tname_stop (n); cs_fail (what, n); }

static void cs_p_quals (struct cs_buf *b, int q)
{
  int any = 0;
  if (q & Q_CONST) { cs_b_str (b, "const"); any = 1; }
  if (q & Q_VOLATILE) { if (any) cs_b_byte (b, ' '); cs_b_str (b, "volatile"); any = 1; }
  if (q & Q_RESTRICT) { if (any) cs_b_byte (b, ' '); cs_b_str (b, "restrict"); any = 1; }
  /* (x86_64's __seg_fs and __seg_gs, clang's address spaces) */
  if (q & Q_FS) { if (any) cs_b_byte (b, ' '); cs_b_str (b, "__attribute__((address_space(257)))"); any = 1; }
  if (q & Q_GS) { if (any) cs_b_byte (b, ' '); cs_b_str (b, "__attribute__((address_space(256)))"); }
}
static void cs_p_rec (struct cs_buf *b, struct cs_rec *r)
{
  cs_b_str (b, cs_pick (r->k == TY_STRUCT, "struct ", cs_pick (r->k == TY_UNION, "union ", "enum ")));
  if (r->tag) cs_b_bytes (b, r->tag, r->tlen);
  else if (r->td) cs_b_bytes (b, r->td, r->tdlen);
  else cs_b_bytes (b, r->loc, r->llen);
}
static void cs_p_type (struct cs_buf *o, struct cs_ty *t, struct cs_buf *in, int sug);
static void cs_p_ty (struct cs_buf *o, struct cs_ty *t, int sug) { struct cs_buf in; cs_b_init (&in); cs_p_type (o, t, &in, sug); }
static void cs_p_params (struct cs_buf *b, struct cs_ty *t, int sug)
{
  long i = 0;
  cs_b_byte (b, '(');
  if (t->proto) {
    while (i < t->np) {
      if (i) cs_b_str (b, ", ");
      cs_p_ty (b, sug ? t->ps[i] : cs_unqual (cs_canon (t->ps[i])), sug);
      i++;
    }
    if (t->var) cs_b_str (b, cs_pick (i, ", ...", ""));
    else if (t->np == 0) cs_b_str (b, "void");
  }
  cs_b_byte (b, ')');
}
static void cs_p_type (struct cs_buf *o, struct cs_ty *t, struct cs_buf *in, int sug)
{
  struct cs_buf n;
  cs_b_init (&n);
  if (!sug || t->k == TY_TYPEOF) t = cs_canon (t);
  if (t->k == TY_PTR) {
    struct cs_ty *p = sug ? t->to : cs_canon (t->to);
    int paren = p->k == TY_ARRAY || p->k == TY_FUNC;
    if (paren) cs_b_byte (&n, '(');
    if (t->ref) cs_b_str (&n, cs_pick (t->ref == 1, "&", "&&")); else cs_b_byte (&n, '*');
    if (t->q & (Q_FS | Q_GS) && !(t->q & 7)) cs_b_byte (&n, ' ');
    cs_p_quals (&n, t->q);
    if (t->q && in->n) cs_b_byte (&n, ' ');
    cs_b_buf (&n, in);
    if (paren) cs_b_byte (&n, ')');
    cs_p_type (o, t->to, &n, sug);
    return;
  }
  if (t->k == TY_ARRAY) {
    cs_b_buf (&n, in);
    cs_b_byte (&n, '[');
    if (t->n >= 0) cs_b_ll (&n, t->n); else if (t->n == -2) cs_b_byte (&n, '*');
    cs_b_byte (&n, ']');
    cs_p_type (o, t->to, &n, sug);
    return;
  }
  if (t->k == TY_FUNC) {
    cs_b_buf (&n, in);
    cs_p_params (&n, t, sug);
    if (t->noret) cs_b_str (&n, " __attribute__((noreturn))");
    cs_p_type (o, sug ? t->to : cs_unqual (cs_canon (t->to)), &n, sug);
    return;
  }
  if (t->q) { cs_p_quals (&n, t->q); cs_b_byte (&n, ' '); }
  if (t->k == TY_TYPEDEF) cs_b_bytes (&n, t->name, t->nlen);
  else if (t->k < TY_COMPLEX) cs_b_str (&n, tyname[t->k]);
  else if (t->k == TY_STRUCT || t->k == TY_UNION || t->k == TY_ENUM) cs_p_rec (&n, t->rec);
  else if (t->k == TY_COMPLEX) { cs_b_str (&n, "_Complex "); cs_p_ty (&n, t->to, sug); }
  else if (t->k == TY_ATOMIC) { cs_b_str (&n, "_Atomic("); cs_p_ty (&n, t->to, sug); cs_b_byte (&n, ')'); }
  else if (t->k == TY_VECTOR) {
    cs_b_str (&n, "__attribute__((__vector_size__(");
    cs_b_ll (&n, t->n / cs_ty_size (t->to));
    cs_b_str (&n, " * sizeof(");
    cs_p_ty (&n, t->to, sug);
    cs_b_str (&n, ")))) ");
    cs_p_ty (&n, cs_unqual (t->to), sug);
  }
  else if (t->k == TY_BITINT || t->k == TY_UBITINT) { cs_b_str (&n, cs_pick (t->k == TY_UBITINT, "unsigned _BitInt(", "_BitInt(")); cs_b_ll (&n, t->n); cs_b_byte (&n, ')'); }
  else if (t->k == TY_BUILTINFN) cs_b_str (&n, "<builtin>");
  else if (t->k == TY_SVE) cs_b_bytes (&n, t->name, t->nlen);
  else cs_b_str (&n, "?");
  cs_b_buf (o, &n);
  if (in->n) { if (in->p[0] != '[') cs_b_byte (o, ' '); cs_b_buf (o, in); }
}
#include "cs_l.c"
/* C++'s classes (cx_c.c) */
static int cx_member (struct node *m, struct cs_rec *r);
static void cx_class_done (struct cs_rec *r);
static int cx_outside_def (struct node *n);
static struct cs_ex *cx_member_named (struct node *n);
static int cx_static_member (struct node *m, struct cs_rec *r);
static int cx_sdat_outside (struct cs_spec *spc, struct node *id);
static struct cs_ex *cx_static_named (struct cs_rec *r, struct node *nm, int bare);
static struct cs_ex *cx_static_on (struct cs_ex *b, struct cs_rec *r, struct node *nm);
static int cx_plain_obj (struct cs_ex *o);
static struct cs_ex *cx_method_ref (struct cs_ex *b, int arrow, struct cs_rec *r, struct node *nm);
static void cx_outside_structor (struct node *n);
static struct cs_rec *cx_class_with (struct cs_ty *t, int kind);
static struct cs_ex *cx_decl_ctor (struct cs_decl *d, struct node *init, struct node *cargs, struct node *where, int at);
static struct cs_ex *cx_construct (struct node *n);
static struct cs_ex *cx_named_cast (struct node *n);
static struct cs_ex *cx_typeid (struct node *n);
static struct cs_ex *cx_new (struct node *n);
static int cx_usual_op (struct cs_decl *d);
static int cx_newdel_name (unsigned char *p, long n);
static struct cs_ex *cx_delete (struct node *n);
static int cx_is_ref (struct cs_ty *t);
static struct cs_ex *cx_deref (struct cs_ex *e);
static struct cs_ex *cx_bind (struct cs_ty *rt, struct cs_ex *a, struct node *where);
static void cx_ref_decl (struct cs_decl *d, struct cs_ex *e, int where, struct node *at);
static struct cs_st *cx_locals (struct cs_decl *fn, struct cs_st *body);
static struct cs_decl *cx_overload_of (struct cs_decl *old, struct cs_ty *ft);
static void cx_fn_named (struct cs_decl *d, struct cs_decl *was, struct node *where);
static void cx_fn_defdel (struct cs_decl *d, struct node *id);
static struct cs_ex *cx_call_pick (struct cs_ex *f, struct cs_ex **a, long na, struct node *where);
static int cx_has_overloads (struct cs_decl *d);
static struct cs_ex *cx_operator (unsigned char *sign, long slen, struct cs_ex **a, long na, int post, struct node *where);
static int cx_op_kind (struct cs_ex *x);
static struct cs_ex *cx_conv_to (struct cs_ty *lt, struct cs_ex *r);
static struct cs_ex *cx_truth (struct cs_ex *x, struct node *where);
static struct cs_ex *cx_int_conv (struct cs_ex *x, struct node *where);
static struct cs_ex *cx_user_conv (struct cs_ty *pt, struct cs_ex *x, int ctx, struct node *where);
static int cx_plain_copy (struct cs_rec *r);
static void cx_copy_check (struct cs_ty *t, struct cs_ex *x, int what, struct node *where);
static int cx_assigning;
static struct cs_ex *cx_byval_arg (struct cs_ty *pt, struct cs_ex *a);
static struct cs_ex *cx_copy_value (struct cs_ty *t, struct cs_ex *x, struct node *src);
/* (C++, Q9: the functions argument-dependent lookup found for the call read now, cx_adl) */
static struct cs_decl *cx_adl_c[256];
static long cx_adl_n;
static void cx_adl (unsigned char *p, long n, struct cs_ex **a, long na, struct node *where);
/* C++'s default arguments (Q12) */
static struct cs_ex *cx_dflt_read (struct node *n, struct cs_ty *pt);
static void cx_dflt_add (struct cs_decl *d, struct cs_pdecl *ps, long np, struct cs_decl *was, struct node *where);
static long cx_dflt_fill (struct cs_decl *d, struct cs_ex ***pa, long na, struct node *where);
static long cx_nreq (struct cs_decl *d);
static struct cs_ex *cx_dflt_copy (struct cs_ex *e, struct node *where);
static struct cs_ex *cx_dflt_written (struct cs_decl *d, long i);
/* C++'s scoped enums (Q14) */
static struct cs_rec *cx_scoped (struct cs_ty *t);
static struct cs_ex *cx_enum_named (struct cs_rec *r, struct node *nm, struct node *where);
static void cx_scoped_op (unsigned char *sign, long slen, struct cs_ex **a, long na, struct node *where);
static void cx_scoped_conv (struct cs_ty *lt, struct cs_ex *r);
static void cx_scoped_fail (struct node *where);
static int cx_zinit;
/* C++'s access (Q15) */
static int cx_acc_item (struct node *m, struct cs_rec *r);
static void cx_acc_begin (struct cs_rec *r, struct node *n);
/* C++'s nested types (Q16) */
static void cx_nested (struct cs_rec *r, struct node *where);
static int cx_member_type (struct node *m, struct cs_rec *r);
static struct cs_rec *cx_friend_cls (struct node *specs, struct cs_rec *r);
static void cx_acc_field (struct cs_rec *r, struct cs_field *f, struct node *where);
static void cx_acc_dtor (struct cs_ty *t, struct node *where);
static void cx_acc_fn (struct cs_decl *d, struct node *where);
static void cx_aggr_check (struct cs_ty *t, struct node *where);
static void cx_adl_friends (struct cs_rec *r, unsigned char *p, long n, struct node *where);
static void cx_friend_defs (struct cs_rec *r);
static void cx_acc_check (struct cs_rec *r, int acc, unsigned char *nm, long ln, int what, struct node *where);
static struct cs_decl *cx_structor_of (struct cs_rec *r, int kind);
/* C++'s auto, static_assert, constexpr and if constexpr (Q17) */
static struct cs_rec *cx_names_rec (struct node *w);   /* C++ (M2 Q18): the class a name names (cs_d.c) */
static int cx_derives (struct cs_rec *d, struct cs_rec *b);   /* C++ (M2 Q18, cx_c.c) */
static int cx_base_to (struct cs_rec *d, struct cs_rec *b, int *k);      /* C++ (M2 Q21, cx_c.c) */
static int cx_base_count (struct cs_rec *d, struct cs_rec *b);           /* C++ (M2 Q21, cx_c.c) */
static int cx_base_k_of (struct cs_rec *d, struct cs_rec *b);           /* C++ (M2 Q21, cx_c.c) */
static void cx_ambiguous_base (struct cs_rec *d, struct cs_rec *b, struct node *where);   /* C++ (M2 Q21, cx_c.c) */
static struct cs_rec *cx_name_base (struct cs_rec *r, unsigned char *p, long n, struct node *where);  /* C++ (M2 Q21, cx_c.c) */
/* C++'s base access and using-declarations in a class (M2 Q24, cx_c.c) */
static int cx_nohop;
static void cx_hop_check (struct cs_rec *c, int k, int first, unsigned char *nm, long ln, struct node *where);
static int cx_name_k (struct cs_rec *r, unsigned char *p, long n, struct node *where);   /* C++ (M2 Q21, cx_c.c) */
static struct cs_ex *cx_base_subk (struct cs_ex *b, int arrow, struct cs_rec *r, int k);   /* C++ (M2 Q21, cs_x.c) */
static void cx_up_check (struct cs_rec *from, struct cs_rec *to, struct node *where);
static struct cx_using *cx_using_of (struct cs_rec *r, unsigned char *p, long n);
static struct cs_rec *cx_decl_cls (struct cs_rec *r, unsigned char *p, long n);
static int cx_acc_ok (struct cs_rec *r, int acc);
static int cx_using_member (struct node *m, struct cs_rec *r);
static void cx_using_acc (struct cs_rec *r, struct cx_using *u, struct node *where);
static void cx_vdtor_decl (struct cs_rec *r, struct cs_decl *d, struct node *n);
static struct cs_decl *cx_abstract (struct cs_rec *r);
static int cx_mdepth;
static int cx_noacc;    /* (cx_usable checks no access: a function a using-declaration brought, M2 Q24) */   /* (cs_member_of's depth through bases: the class a member is named on is its first) */
/* C++'s abstract classes (M2 Q20, cx_c.c) */
static void cx_abs_check (struct cs_ty *t, int what, unsigned char *nm, long ln, struct node *where);
static struct cs_ex *cx_auto_pre;   /* the value of a variable declared with auto, read once for its type (cx_auto_decl) */
static void cx_auto_check (struct cs_spec *spc, struct cs_ty *t, int where, struct node *init, struct node *cargs, struct node *id);
static struct cs_ty *cx_auto_decl (struct cs_decl *d, struct cs_ty *t, struct node **init, struct node **cargs, struct node *where);
static struct cs_ex *cx_cexpr_ctor (struct cs_decl *d, struct node *init, struct node *cargs, struct node *where);
static struct cs_ex *cx_auto_ret (struct cs_ex *e, struct node *where);
static void cx_auto_used (struct cs_ty *ft, struct node *where);
static struct cs_ex *cx_cexpr_value (struct cs_decl *d, struct cs_ex *e, struct node *where);
static int cx_ce_call (struct cs_ex *e, long long *v);
static int cx_ce_mem (struct cs_ex *e, long long *v);
static void cx_static_assert (struct cs_ex *c, struct cs_ex *msg, struct node *where);
static struct cs_st *cx_if_constexpr (struct node *n);
static struct cs_ex *cx_ce_fold (struct cs_ex *x, struct node *where);
static void cx_ce_write (struct cs_ex *l, struct node *where);
static int cx_ce_hascall (struct cs_ex *e);
static struct cs_ex *cx_ce_lit (long long n, struct cs_ty *t);
#include "cs_e.c"
#include "cs_x.c"
#include "cs_d.c"
#include "cx_c.c"
#include "cx_t.c"
#include "cl_u.c"
#include "cl_t.c"
#include "cl_x.c"
#include "cl_w.c"
#include "cl_h.c"
#include "cl_a.c"
#include "cl_m.c"
