/* Copyright (C) 2026 Nico Verrijdt
   This file is part of ttp. It is free software: you can redistribute it
   and/or modify it under the terms of the GNU General Public License as
   published by the Free Software Foundation, version 3 of the License.
   It comes with no warranty. See the file LICENSE for the full text.  */

/* c.c: dev source of tools/c.ff, the C parser's library: nodes, output,
   the lexer of a gcc-preprocessed .i and a recursive-descent parser of GNU C
   as glibc writes it, its parse tree a tree of nodes (see cparse.ff's
   comment for the shapes). */
#include "c.h"

/* ---- tokens and names ---- */
enum { T_EOF, T_ID, T_NUM, T_CHR, T_STR, T_P, T_DIR };
enum {
  P_ELL, P_SHLEQ, P_SHREQ, P_ARROW, P_INC, P_DEC, P_SHL, P_SHR, P_LE, P_GE, P_EQ, P_NE, P_ANDAND, P_OROR,
  P_MULEQ, P_DIVEQ, P_MODEQ, P_ADDEQ, P_SUBEQ, P_ANDEQ, P_OREQ, P_XOREQ, P_HASHHASH,
  P_LBRACK, P_RBRACK, P_LPAR, P_RPAR, P_LBRACE, P_RBRACE, P_DOT, P_AMP, P_STAR, P_PLUS, P_MINUS,
  P_TILDE, P_NOT, P_DIV, P_MOD, P_LT, P_GT, P_XOR, P_OR, P_QUEST, P_COLON, P_SEMI, P_ASSIGN,
  P_COMMA, P_HASH, P_AT, P_N,
  /* C++'s, lexed only in C++ (c_lang): not among C's P_N */
  P_SCOPE, P_DOTSTAR, P_ARROWSTAR
};
static char *ptext[] = {
  "...", "<<=", ">>=", "->", "++", "--", "<<", ">>", "<=", ">=", "==", "!=", "&&", "||",
  "*=", "/=", "%=", "+=", "-=", "&=", "|=", "^=", "##",
  "[", "]", "(", ")", "{", "}", ".", "&", "*", "+", "-",
  "~", "!", "/", "%", "<", ">", "^", "|", "?", ":", ";", "=",
  ",", "#", "@", "",
  "::", ".*", "->*"
};

/* keywords: a class each */
enum {
  K_NONE, K_STORAGE, K_QUAL, K_FUNC, K_TYPE, K_STRUCT, K_ENUM, K_TYPEOF, K_ALIGNAS, K_BITINT, K_ATOMIC,
  K_ATTR, K_EXT, K_ASM, K_SIZEOF, K_REAL, K_GENERIC, K_OFFSETOF, K_VAARG, K_TYPESCOMPAT, K_CONVERT,
  K_STATICASSERT, K_LABEL, K_IF, K_ELSE, K_WHILE, K_DO, K_FOR, K_SWITCH, K_CASE, K_DEFAULT, K_GOTO,
  K_CONTINUE, K_BREAK, K_RETURN, K_TYPEDEF,
  K_CXX   /* a keyword of C++ alone (c_lang): its parser's */
};
static char *kwords[] = {
  "typedef", "extern", "static", "auto", "register", "__thread", "_Thread_local", "thread_local",
  "const", "__const", "__const__", "volatile", "__volatile", "__volatile__", "restrict", "__restrict", "__restrict__",
  "__seg_fs", "__seg_gs",
  "inline", "__inline", "__inline__", "_Noreturn",
  "void", "char", "short", "int", "long", "float", "double", "signed", "__signed", "__signed__", "unsigned",
  "_Bool", "_Complex", "__complex", "__complex__", "_Imaginary", "__int128", "_Float16", "_Float32", "_Float64",
  "_Float128", "_Float32x", "_Float64x", "_Float128x", "__float128", "__float80", "__ibm128", "__fp16", "__bf16",
  "_Fract", "_Accum", "_Sat",
  "_Decimal32", "_Decimal64", "_Decimal128", "__auto_type", "bool", "constexpr",
  "struct", "union", "enum", "typeof", "__typeof", "__typeof__", "typeof_unqual", "__typeof_unqual__",
  "_Alignas", "alignas", "_BitInt", "_Atomic", "__attribute__", "__attribute", "__extension__",
  "asm", "__asm", "__asm__", "sizeof", "_Alignof", "alignof", "__alignof", "__alignof__",
  "__real__", "__real", "__imag__", "__imag", "_Generic", "__builtin_offsetof", "__builtin_va_arg",
  "__builtin_types_compatible_p", "__builtin_convertvector", "_Static_assert", "static_assert", "__label__",
  "if", "else", "while", "do", "for", "switch", "case", "default", "goto", "continue", "break", "return", 0
};
/* C++ (c_lang (1)): g++ -std=gnu++17's keywords that C has not, and C's that are
   identifiers in g++ and not reserved names there (C's _Bool, _Generic ... are
   identifiers in g++ too, but reserved ones that no program declares, and
   libstdc++ declares none of them: they stay C's keywords, as csema's prelude
   of builtins is C and says _Bool) */
static char *cxxwords[] = {
  "class", "namespace", "template", "typename", "this", "new", "delete", "virtual", "operator",
  "public", "private", "protected", "friend", "mutable", "explicit", "using", "try", "catch", "throw",
  "true", "false", "nullptr", "dynamic_cast", "static_cast", "const_cast", "reinterpret_cast", "typeid",
  "decltype", "noexcept", "export", "wchar_t", "char16_t", "char32_t", "__decltype", 0
};
static char *conlywords[] = { "restrict", "typeof_unqual", 0 };
/* C++'s alternative tokens: an operator, spelled as a word */
static char *altwords[] = { "and", "and_eq", "bitand", "bitor", "compl", "not", "not_eq", "or", "or_eq", "xor", "xor_eq", 0 };
static int altids[] = { P_ANDAND, P_ANDEQ, P_AMP, P_OR, P_TILDE, P_NOT, P_NE, P_OROR, P_OREQ, P_XOR, P_XOREQ };
static int c_cxx;   /* the units parsed are C++ (lane A-cxx's M0: tokens and extern "C") */
void c_lang (int cxx) { c_cxx = cxx; }
int c_is_cxx (void) { return c_cxx; }
static int kclass[] = {
  K_TYPEDEF, K_STORAGE, K_STORAGE, K_STORAGE, K_STORAGE, K_STORAGE, K_STORAGE, K_STORAGE,
  K_QUAL, K_QUAL, K_QUAL, K_QUAL, K_QUAL, K_QUAL, K_QUAL, K_QUAL, K_QUAL,
  K_QUAL, K_QUAL,
  K_FUNC, K_FUNC, K_FUNC, K_FUNC,
  K_TYPE, K_TYPE, K_TYPE, K_TYPE, K_TYPE, K_TYPE, K_TYPE, K_TYPE, K_TYPE, K_TYPE, K_TYPE,
  K_TYPE, K_TYPE, K_TYPE, K_TYPE, K_TYPE, K_TYPE, K_TYPE, K_TYPE, K_TYPE,
  K_TYPE, K_TYPE, K_TYPE, K_TYPE, K_TYPE, K_TYPE, K_TYPE, K_TYPE, K_TYPE,
  K_TYPE, K_TYPE, K_TYPE,
  K_TYPE, K_TYPE, K_TYPE, K_TYPE, K_TYPE, K_STORAGE,
  K_STRUCT, K_STRUCT, K_ENUM, K_TYPEOF, K_TYPEOF, K_TYPEOF, K_TYPEOF, K_TYPEOF,
  K_ALIGNAS, K_ALIGNAS, K_BITINT, K_ATOMIC, K_ATTR, K_ATTR, K_EXT,
  K_ASM, K_ASM, K_ASM, K_SIZEOF, K_SIZEOF, K_SIZEOF, K_SIZEOF, K_SIZEOF,
  K_REAL, K_REAL, K_REAL, K_REAL, K_GENERIC, K_OFFSETOF, K_VAARG,
  K_TYPESCOMPAT, K_CONVERT, K_STATICASSERT, K_STATICASSERT, K_LABEL,
  K_IF, K_ELSE, K_WHILE, K_DO, K_FOR, K_SWITCH, K_CASE, K_DEFAULT, K_GOTO, K_CONTINUE, K_BREAK, K_RETURN
};

struct sym { unsigned char *p; long len; int kw; int istype; int level; int decl; struct tok *tag; struct cns *ns; int qty; struct tok *qtag; };
/* (istype 2: in C++, a struct's, union's or enum's tag, a type by its name alone (tag: its struct, union
   or enum token); decl: the name has a binding now, an ordinary one if istype is 0) */
/* (C++, Q9: a name as a namespace's full name (io::fmt; a global one's is the name itself): ns the namespace it
   names (an alias's, the namespace it stands for), qty its kind as a qualified name (io::Buf: 2 a tag, 1 a typedef,
   0 none of them) and qtag a tag's struct, union or enum token) */
/* C++'s namespaces (Q9): one by its full name, the one around it, inline; what its openings declared at its scope (the
   names cparse tells types by), and its using-directives' namespaces, bound again where it is opened again */
struct cent { struct sym *s; int ty; struct tok *tag; };
struct cns { struct sym *full; struct cns *up; int inl; struct cent *ents; long nents, rooments; struct cns **dirs; long ndirs, roomdirs; };
struct tok { int kind; int id; long len; unsigned char *p; long ln; struct sym *sym; };
struct binding { struct sym *s; int istype; int level; int decl; };

/* what the tree does not show, by node: where a statement or a name begins, a parenthesized expression's parentheses */
struct cmark { struct node *n; long off; long parens; };
struct cstate {
  unsigned char *obuf; long on;
  struct tok *toks; long ntok; long room; long at;
  struct sym **tab; long tabn; long nsym;
  struct binding *undo; long nundo; long roomundo; int level;
  char *name;
  struct node *none;
  unsigned char *src;
  struct cmark *marks; long nmarks; long roommarks;
  /* C++ (Q9): the global namespace, the namespace whose scope is open now and its level; nsquiet: names bound again,
     not declared */
  struct cns *nsroot, *nsc; int nslevel, nsquiet; long qmark; int newtype;
};
static struct cstate *S;

/* ---- the marks ---- */
static struct cmark *mark_of (struct node *n, int make)
{
  long at, m;
  if (!S->roommarks) { S->roommarks = 4096; while (S->roommarks < S->ntok / 2) S->roommarks = S->roommarks * 2; S->marks = alloc (S->roommarks * sizeof (struct cmark)); }
  if (make && (S->nmarks + 1) * 2 > S->roommarks) {
    struct cmark *o = S->marks;
    long oldn = S->roommarks, i = 0;
    S->roommarks = oldn * 2;
    S->marks = alloc (S->roommarks * sizeof (struct cmark));
    while (i < oldn) {
      if (o[i].n) {
        at = ((long) o[i].n >> 4) & (S->roommarks - 1);
        while (S->marks[at].n) at = (at + 1) & (S->roommarks - 1);
        S->marks[at] = o[i];
      }
      i++;
    }
  }
  m = S->roommarks - 1;
  at = ((long) n >> 4) & m;
  while (S->marks[at].n && S->marks[at].n != n) at = (at + 1) & m;
  if (!S->marks[at].n) {
    if (!make) return 0;
    S->marks[at].n = n;
    S->nmarks++;
  }
  return &S->marks[at];
}
long c_off_of (struct node *n) { struct cmark *c = mark_of (n, 0); if (c) return c->off; return 0; }
long c_parens_of (struct node *n) { struct cmark *c = mark_of (n, 0); if (c) return c->parens; return 0; }
static void mark_off (struct node *n, unsigned char *p) { struct cmark *c = mark_of (n, 1); if (!c->off) c->off = p - S->src + 1; }
static void mark_paren (struct node *n) { struct cmark *c = mark_of (n, 1); c->parens = c->parens + 1; }

/* ---- small things ---- */
long cstrlen (char *s) { long n = 0; while (s[n]) n++; return n; }
int same (unsigned char *p, long n, char *s)
{
  long i = 0;
  while (i < n) { if (s[i] == 0 || p[i] != (unsigned char) s[i]) return 0; i++; }
  return s[n] == 0;
}
static void copy (unsigned char *d, unsigned char *s, long n) { long i = 0; while (i < n) { d[i] = s[i]; i++; } }

static void st_init (void)
{
  if (S) return;
  S = alloc (sizeof (struct cstate));
  S->obuf = alloc (65536);
}
/* a unit's parser state: its marks are read after its parse; the output buffer stays */
void *c_state_get (void) { return S; }
void c_state_set (void *x)
{
  struct cstate *n = x;
  if (S && n != S) { n->obuf = S->obuf; n->on = S->on; }
  S = n;
}
void c_state_new (void)
{
  struct cstate *o = S;
  S = alloc (sizeof (struct cstate));
  /* (and the tokens' array: nothing reads the tokens after a parse) */
  if (o) { S->obuf = o->obuf; S->on = o->on; S->toks = o->toks; S->room = o->room; }
  else S->obuf = alloc (65536);
}
void out_flush (void)
{
  long p = 0;
  while (p < S->on) {
    long w = cp_write (1, S->obuf + p, S->on - p);
    if (w <= 0) { err_str ("cannot write the output\n"); cp_exit (1); }
    p += w;
  }
  S->on = 0;
}
void out_bytes (unsigned char *p, long n)
{
  st_init ();
  if (S->on + n > 65536) out_flush ();
  if (n > 65536) { long w = 0; while (w < n) { long k = cp_write (1, p + w, n - w); if (k <= 0) c_fail ("cannot write the output"); w += k; } return; }
  copy (S->obuf + S->on, p, n);
  S->on += n;
}
void out_str (char *s) { out_bytes ((unsigned char *) s, cstrlen (s)); }
static long numtext (long v, unsigned char *b)
{
  unsigned char t[24];
  long n = 0, k = 0;
  int neg = v < 0;
  if (v == 0) t[n++] = '0';
  while (v != 0) { long d = v % 10; if (d < 0) d = -d; t[n++] = '0' + d; v = v / 10; }
  if (neg) b[k++] = '-';
  while (n > 0) b[k++] = t[--n];
  return k;
}
void out_num (long v) { unsigned char b[24]; out_bytes (b, numtext (v, b)); }
void err_bytes (unsigned char *p, long n) { cp_write (2, p, n); }
void err_str (char *s) { err_bytes ((unsigned char *) s, cstrlen (s)); }
void err_num (long v) { unsigned char b[24]; err_bytes (b, numtext (v, b)); }
void c_fail (char *s)
{
  err_str ("cparse: ");
  if (S && S->name) { err_str (S->name); err_str (": "); }
  err_str (s);
  err_str ("\n");
  cp_exit (1);
}

/* ---- nodes ---- */
struct node *nd_text (unsigned char *p, long n)
{
  struct node *k = alloc (sizeof (struct node));
  k->text = p;
  k->len = n;
  return k;
}
struct node *nd (char *kind) { return nd_text ((unsigned char *) kind, cstrlen (kind)); }
void nd_add (struct node *n, struct node *k)
{
  if (n->count == n->room) {
    long more = n->room * 2 + 4, i = 0;
    struct node **ks = alloc (more * sizeof (struct node *));
    while (i < n->count) { ks[i] = n->kids[i]; i++; }
    n->kids = ks;
    n->room = more;
  }
  n->kids[n->count] = k;
  n->count++;
}
struct node *nd_kid (struct node *n, long i) { return i < n->count ? n->kids[i] : 0; }
int nd_is (struct node *n, char *s) { return n && same (n->text, n->len, s); }
int nd_leaf (struct node *n) { return n->count == 0; }
static int is_layer (struct node *n)
{
  long i = 0;
  if (n->len < 2 || n->text[n->len - 1] != ':') return 0;
  while (i < n->len - 1) { if (n->text[i] < '0' || n->text[i] > '9') return 0; i++; }
  return 1;
}
/* FF.pm's layers: a node of more than 255 children holds them in layers
   0: 1: ..., 255 each (255 * 255 each a level deeper) */
static void layers_of (struct node *n, struct node **k, long c)
{
  long per = 255, i = 0, l = 0;
  if (c <= 255) { long j = 0; while (j < c) { nd_add (n, k[j]); j++; } return; }
  while (c > per * 255) per = per * 255;
  while (i < c) {
    long e = i + per < c ? i + per : c;
    unsigned char b[24];
    long m = numtext (l, b);
    unsigned char *t = alloc (m + 1);
    struct node *y;
    copy (t, b, m);
    t[m] = ':';
    y = nd_text (t, m + 1);
    layers_of (y, k + i, e - i);
    nd_add (n, y);
    l++;
    i = e;
  }
}
void nd_layer (struct node *n)
{
  long i = 0;
  while (i < n->count) { nd_layer (n->kids[i]); i++; }
  if (n->count > 255) {
    struct node **k = n->kids;
    long c = n->count;
    n->kids = 0; n->count = 0; n->room = 0;
    layers_of (n, k, c);
  }
}
static void flat_into (struct node *to, struct node *n)
{
  long i = 0;
  while (i < n->count) {
    struct node *k = n->kids[i];
    if (is_layer (k)) flat_into (to, k); else nd_add (to, k);
    i++;
  }
}
/* the children through their layers, at every level */
void nd_flat (struct node *n)
{
  long i = 0, has = 0;
  while (i < n->count) { if (is_layer (n->kids[i])) has = 1; i++; }
  if (has) {
    struct node t;
    t.count = 0; t.room = 0; t.kids = 0;
    flat_into (&t, n);
    n->kids = t.kids; n->count = t.count; n->room = t.room;
  }
  i = 0;
  while (i < n->count) { nd_flat (n->kids[i]); i++; }
}

/* ---- names ---- */
static long hashof (unsigned char *p, long n)
{
  long h = 5381, i = 0;
  while (i < n) { h = (h * 33 + p[i]) & 0xfffffff; i++; }
  return h;
}
static struct sym *intern (unsigned char *p, long n)
{
  long i;
  if (S->nsym * 2 >= S->tabn) {
    long m = S->tabn ? S->tabn * 2 : 4096, j = 0;
    struct sym **t = alloc (m * sizeof (struct sym *));
    while (j < S->tabn) {
      struct sym *s = S->tab[j];
      if (s) { long k = hashof (s->p, s->len) & (m - 1); while (t[k]) k = (k + 1) & (m - 1); t[k] = s; }
      j++;
    }
    S->tab = t;
    S->tabn = m;
  }
  i = hashof (p, n) & (S->tabn - 1);
  while (S->tab[i]) {
    struct sym *s = S->tab[i];
    if (s->len == n) { long j = 0; while (j < n && s->p[j] == p[j]) j++; if (j == n) return s; }
    i = (i + 1) & (S->tabn - 1);
  }
  {
    struct sym *s = alloc (sizeof (struct sym));
    s->p = p; s->len = n;
    S->tab[i] = s;
    S->nsym++;
    return s;
  }
}
static void ns_bound (struct sym *s, int ty);
static void bind_sym (struct sym *s, int ty)
{
  if (S->nundo == S->roomundo) {
    long m = S->roomundo * 2 + 64, i = 0;
    struct binding *u = alloc (m * sizeof (struct binding));
    while (i < S->nundo) { u[i] = S->undo[i]; i++; }
    S->undo = u;
    S->roomundo = m;
  }
  S->undo[S->nundo].s = s;
  S->undo[S->nundo].istype = s->istype;
  S->undo[S->nundo].level = s->level;
  S->undo[S->nundo].decl = s->decl;
  S->nundo++;
  s->istype = ty;
  s->level = S->level;
  s->decl = 1;
  if (c_cxx && !S->nsquiet && S->nsc && S->level == S->nslevel) ns_bound (s, ty);
}
/* ---- C++'s namespaces (Q9) ---- */
/* the name s in the namespace c, as its full name (s itself in the global namespace) */
static struct sym *ns_qsym (struct cns *c, struct sym *s)
{
  unsigned char *b;
  long n, i = 0, j = 0;
  if (!c->full) return s;
  n = c->full->len + 2 + s->len;
  b = alloc (n);
  while (i < c->full->len) { b[i] = c->full->p[i]; i++; }
  b[i++] = ':';
  b[i++] = ':';
  while (j < s->len) { b[i++] = s->p[j]; j++; }
  return intern (b, n);
}
/* s bound in c's scope as ty (with its tag): in c's list, and the kind of its full name */
static void ns_note (struct cns *c, struct sym *s, int ty)
{
  struct sym *q = ns_qsym (c, s);
  q->qty = ty;
  q->qtag = s->tag;
  if (!c->full) return;
  if (c->nents == c->rooments) {
    long m = c->rooments * 2 + 16, i = 0;
    struct cent *a = alloc (m * sizeof (struct cent));
    while (i < c->nents) { a[i] = c->ents[i]; i++; }
    c->ents = a;
    c->rooments = m;
  }
  c->ents[c->nents].s = s;
  c->ents[c->nents].ty = ty;
  c->ents[c->nents].tag = s->tag;
  c->nents++;
}
/* a name declared at the scope of the namespace open now: its, and its outer ones' while it is inline */
static void ns_bound (struct sym *s, int ty)
{
  struct cns *c = S->nsc;
  ns_note (c, s, ty);
  while (c->inl && c->up) { c = c->up; ns_note (c, s, ty); }
}
/* c's names bound again in the scope open now (its opening, a using-directive of it) */
static void ns_bind_all (struct cns *c, long from)
{
  long i = from;
  S->nsquiet++;
  while (i < c->nents) { struct cent *e = &c->ents[i]; e->s->tag = e->tag; bind_sym (e->s, e->ty); i++; }
  S->nsquiet--;
}
/* the namespace named s in c (an alias's: the one it stands for), 0 if none */
static struct cns *ns_child (struct cns *c, struct sym *s) { return ns_qsym (c, s)->ns; }
/* the namespace a name s means from where the parser is: in the namespace open now, then the ones around it */
static struct cns *ns_find (struct sym *s)
{
  struct cns *c = S->nsc;
  while (c) { struct cns *r = ns_child (c, s); if (r) return r; c = c->up; }
  return 0;
}
static long scope_in (void) { S->level++; return S->nundo; }
static void scope_out (long mark)
{
  while (S->nundo > mark) {
    struct binding *b = &S->undo[--S->nundo];
    b->s->istype = b->istype;
    b->s->decl = b->decl;
    b->s->level = b->level;
  }
  S->level--;
}

/* ---- the lexer ---- */
static void push_tok (int kind, int id, unsigned char *p, long n, long ln)
{
  struct tok *t;
  if (S->ntok == S->room) {
    long m = S->room * 2 + 1024, i = 0;
    struct tok *a = alloc (m * sizeof (struct tok));
    while (i < S->ntok) { a[i] = S->toks[i]; i++; }
    S->toks = a;
    S->room = m;
  }
  t = &S->toks[S->ntok++];
  t->kind = kind; t->id = id; t->p = p; t->len = n; t->ln = ln; t->sym = 0;
  if (kind == T_ID) t->sym = intern (p, n);
}
static int idch (unsigned char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_' || c == '$' || (c >= '0' && c <= '9') || c >= 128; }
static int digit (unsigned char c) { return c >= '0' && c <= '9'; }
static int raw_end (unsigned char *p, unsigned char *d, long dn) { long k = 0; while (k < dn) { if (p[k] != d[k]) return 0; k++; } return 1; }
static void lex (unsigned char *s, long n)
{
  long i = 0, ln = 1;
  int bol = 1;
  while (i < n) {
    unsigned char c = s[i];
    long j;
    if (c == '\n') { ln++; i++; bol = 1; continue; }
    if (c == ' ' || c == '\t' || c == '\r' || c == '\f' || c == '\v') { i++; continue; }
    if (c == '\\' && i + 1 < n && s[i + 1] == '\n') { i += 2; ln++; continue; }
    if (c == '#' && bol) {
      long e;
      j = i + 1;
      while (j < n && (s[j] == ' ' || s[j] == '\t')) j++;
      e = j;
      while (e < n && s[e] != '\n') e++;
      if ((j < n && digit (s[j])) || (e - j >= 4 && same (s + j, 4, "line"))) { i = e; continue; }
      j = e;
      while (j > i && (s[j - 1] == ' ' || s[j - 1] == '\t' || s[j - 1] == '\r')) j--;
      push_tok (T_DIR, 0, s + i, j - i, ln);
      i = e;
      continue;
    }
    bol = 0;
    j = i;
    /* C++11's raw string: (u8|u|U|L)?R"d( ... )d", newlines and all, as g++ -E keeps it */
    if (c_cxx && (c == 'R' || c == 'L' || c == 'U' || c == 'u')) {
      long r = i;
      if (c == 'u' && r + 1 < n && s[r + 1] == '8') r += 2; else if (c != 'R') r++;
      if (r + 1 < n && s[r] == 'R' && s[r + 1] == '"') {
        long d = r + 2, dn = 0, e, l0 = ln;
        while (d + dn < n && s[d + dn] != '(') dn++;
        e = d + dn + 1;
        while (e < n && !(s[e] == ')' && e + dn + 1 < n && s[e + 1 + dn] == '"' && raw_end (s + e + 1, s + d, dn))) { if (s[e] == '\n') ln++; e++; }
        if (e >= n) c_fail ("a raw string without its end");
        e += dn + 2;
        push_tok (T_STR, 0, s + i, e - i, l0);
        i = e;
        continue;
      }
    }
    if (c_cxx && i + 1 < n) {
      int id = -1;
      if (c == ':' && s[i + 1] == ':') id = P_SCOPE;
      else if (c == '.' && s[i + 1] == '*') id = P_DOTSTAR;
      else if (c == '-' && s[i + 1] == '>' && i + 2 < n && s[i + 2] == '*') id = P_ARROWSTAR;
      if (id >= 0) { push_tok (T_P, id, s + i, cstrlen (ptext[id]), ln); i += cstrlen (ptext[id]); continue; }
    }
    if (c == 'L' || c == 'U' || c == 'u') {
      j = i + 1;
      if (c == 'u' && j < n && s[j] == '8') j++;
      if (j < n && (s[j] == '\'' || s[j] == '"')) c = s[j]; else j = i;
    }
    if (c == '\'' || c == '"') {
      unsigned char q = c;
      j++;
      while (j < n && s[j] != q) { if (s[j] == '\\') j++; if (j < n && s[j] == '\n') c_fail ("a newline in a literal"); j++; }
      if (j >= n) c_fail ("a literal without its end");
      j++;
      push_tok (q == '"' ? T_STR : T_CHR, 0, s + i, j - i, ln);
      i = j;
      continue;
    }
    if (digit (c) || (c == '.' && i + 1 < n && digit (s[i + 1]))) {
      j = i + 1;
      while (j < n) {
        unsigned char d = s[j];
        if ((d == '+' || d == '-') && (s[j - 1] == 'e' || s[j - 1] == 'E' || s[j - 1] == 'p' || s[j - 1] == 'P')) { j++; continue; }
        if (d == '\'' && j + 1 < n && idch (s[j + 1])) { j += 2; continue; }
        if (idch (d) || d == '.') { j++; continue; }
        break;
      }
      push_tok (T_NUM, 0, s + i, j - i, ln);
      i = j;
      continue;
    }
    if (idch (c)) {
      j = i + 1;
      while (j < n && idch (s[j])) j++;
      if (c_cxx) {
        long a = 0;
        while (altwords[a] && !(cstrlen (altwords[a]) == j - i && same (s + i, j - i, altwords[a]))) a++;
        if (altwords[a]) { push_tok (T_P, altids[a], s + i, j - i, ln); i = j; continue; }
      }
      push_tok (T_ID, 0, s + i, j - i, ln);
      i = j;
      continue;
    }
    {
      int k = 0, found = -1;
      while (k < P_N) {
        char *t = ptext[k];
        long m = cstrlen (t);
        if (i + m <= n) { long q = 0; while (q < m && s[i + q] == (unsigned char) t[q]) q++; if (q == m) { found = k; break; } }
        k++;
      }
      if (found < 0) { err_str ("cparse: ln "); err_num (ln); err_str (": "); c_fail ("a byte that starts no token"); }
      push_tok (T_P, found, s + i, cstrlen (ptext[found]), ln);
      i += cstrlen (ptext[found]);
    }
  }
  push_tok (T_EOF, 0, s + n, 0, ln);
}

/* ---- the parser's tokens ---- */
static struct tok *tk (long k) { long i = S->at + k; return i < S->ntok ? &S->toks[i] : &S->toks[S->ntok - 1]; }
static int isp (long k, int id) { struct tok *t = tk (k); return t->kind == T_P && t->id == id; }
static int kw (long k) { struct tok *t = tk (k); return t->kind == T_ID ? t->sym->kw : K_NONE; }
static int iskw (long k, char *w) { struct tok *t = tk (k); return t->kind == T_ID && same (t->p, t->len, w); }
static void perr (char *what)
{
  struct tok *t = tk (0);
  err_str ("cparse: ");
  if (S->name) { err_str (S->name); err_str (":"); }
  err_num (t->ln);
  err_str (": ");
  err_str (what);
  err_str (" at '");
  err_bytes (t->p, t->len > 60 ? 60 : t->len);
  err_str ("'\n");
  cp_exit (1);
}
static void next (void) { if (S->at < S->ntok - 1) S->at++; }
static void expect (int id)
{
  if (!isp (0, id)) {
    unsigned char m[40];
    char *w = "expected ";
    long i = 0, k = 0;
    while (w[i]) { m[k++] = w[i]; i++; }
    i = 0;
    while (ptext[id][i]) { m[k++] = ptext[id][i]; i++; }
    m[k] = 0;
    perr ((char *) m);
  }
  next ();
}
static int is_typename (long k) { struct tok *t = tk (k); return t->kind == T_ID && t->sym->kw == K_NONE && t->sym->istype; }
/* C++ (Q9): a qualified name at token k, [::] a :: b :: x, each part a name: its tokens (0 if none: no :: in it) */
static long qual_len (long k)
{
  long i = k;
  int glob = 0;
  if (!c_cxx) return 0;
  if (isp (i, P_SCOPE)) { glob = 1; i++; }
  if (!(tk (i)->kind == T_ID && kw (i) == K_NONE)) return 0;
  i++;
  while (isp (i, P_SCOPE) && tk (i + 1)->kind == T_ID && kw (i + 1) == K_NONE) i += 2;
  if (!glob && i == k + 1) return 0;
  return i - k;
}
/* the full name of the qualified name at k of n tokens, its namespaces found (an alias's, the one it stands for);
   0 where a part before the last is no namespace (a class's name: S::x) */
static struct sym *qual_sym (long k, long n)
{
  long i = k, e = k + n - 1;
  struct cns *c;
  if (isp (i, P_SCOPE)) { c = S->nsroot; i++; }
  else { c = ns_find (tk (i)->sym); i += 2; }
  while (c && i < e) { c = ns_child (c, tk (i)->sym); i += 2; }
  if (!c) return 0;
  return ns_qsym (c, tk (e)->sym);
}
/* the tokens of a qualified name at k that is a type (a typedef's, a tag's), 0 if none */
static long is_qtype (long k)
{
  long n = qual_len (k);
  struct sym *q;
  if (!n) return 0;
  q = qual_sym (k, n);
  if (!q || !q->qty) return 0;
  return n;
}

/* UTF-8, strictly: no overlong form, no surrogate, at most 0x10ffff; the
   length of the form at p, 0 if none */
static long utf8_at (unsigned char *p, long n)
{
  unsigned char c = p[0];
  long m, i;
  if (c < 0x80) return 1;
  if (c >= 0xc2 && c <= 0xdf) m = 2;
  else if (c >= 0xe0 && c <= 0xef) m = 3;
  else if (c >= 0xf0 && c <= 0xf4) m = 4;
  else return 0;
  if (m > n) return 0;
  i = 1;
  while (i < m) { if ((p[i] & 0xc0) != 0x80) return 0; i++; }
  if (c == 0xe0 && p[1] < 0xa0) return 0;
  if (c == 0xed && p[1] >= 0xa0) return 0;
  if (c == 0xf0 && p[1] < 0x90) return 0;
  if (c == 0xf4 && p[1] >= 0x90) return 0;
  return m;
}
/* a token as a node: its bytes (a narrow literal's bytes that are not
   UTF-8 as octal escapes, the same bytes to C), in pieces of up to 255 under
   a node "token" if longer */
static struct node *tok_node (struct tok *t)
{
  unsigned char *p = t->p;
  long n = t->len, i = 0, bad = 0;
  struct node *r;
  while (i < n) { long m = utf8_at (p + i, n - i); if (m == 0) { bad++; m = 1; } i += m; }
  if (bad) {
    unsigned char *q;
    long k = 0;
    if (t->kind != T_STR && t->kind != T_CHR) perr ("a token that is not UTF-8");
    if (p[0] == 'L' || p[0] == 'U' || (p[0] == 'u' && p[1] != '8')) perr ("a wide literal that is not UTF-8");
    q = alloc (n + bad * 3);
    i = 0;
    while (i < n) {
      long m = utf8_at (p + i, n - i);
      if (m == 0) { q[k++] = '\\'; q[k++] = '0' + (p[i] >> 6); q[k++] = '0' + ((p[i] >> 3) & 7); q[k++] = '0' + (p[i] & 7); i++; }
      else { copy (q + k, p + i, m); k += m; i += m; }
    }
    p = q;
    n = k;
  }
  if (n <= 255) return nd_text (p, n);
  r = nd ("token");
  i = 0;
  while (i < n) {
    long e = i + 255;
    if (e >= n) e = n;
    else while (e > i && (p[e] & 0xc0) == 0x80) e--;
    nd_add (r, nd_text (p + i, e - i));
    i = e;
  }
  return r;
}
static struct node *take (void) { struct node *n = tok_node (tk (0)); next (); return n; }
static struct node *nd1 (char *k, struct node *a) { struct node *n = nd (k); nd_add (n, a); return n; }
static struct node *nd2 (char *k, struct node *a, struct node *b) { struct node *n = nd1 (k, a); nd_add (n, b); return n; }
/* C++ (Q9): the qualified name of n tokens as the node :: holding its parts, the leaf :: first for the global
   namespace's (::put, ::io::put); csema finds what it names */
static struct node *qual_node (long n)
{
  struct node *q = nd ("::");
  long e = S->at + n;
  unsigned char *at = tk (0)->p;
  if (isp (0, P_SCOPE)) { nd_add (q, nd ("::")); next (); }
  for (;;) {
    nd_add (q, take ());
    if (S->at >= e) break;
    next ();
  }
  mark_off (q, at);
  return q;
}

/* ---- attributes, strings ---- */
static struct node *string_lit (void)
{
  struct node *a, *n;
  if (tk (0)->kind != T_STR) perr ("expected a string");
  a = take ();
  if (tk (0)->kind != T_STR) return a;
  n = nd1 ("str", a);
  while (tk (0)->kind == T_STR) nd_add (n, take ());
  return n;
}
/* __attribute__((...)): the tokens inside the double parentheses */
static struct node *attribute (void)
{
  struct node *n = nd ("__attribute__");
  long depth = 0;
  next ();
  expect (P_LPAR);
  expect (P_LPAR);
  while (!(depth == 0 && isp (0, P_RPAR))) {
    if (tk (0)->kind == T_EOF) perr ("an attribute without its end");
    if (isp (0, P_LPAR)) depth++;
    if (isp (0, P_RPAR)) depth--;
    nd_add (n, take ());
  }
  expect (P_RPAR);
  expect (P_RPAR);
  return n;
}
/* C23's [[...]]: the tokens inside */
static struct node *std_attribute (void)
{
  struct node *n = nd ("[[]]");
  long depth = 0;
  next ();
  next ();
  while (!(depth == 0 && isp (0, P_RBRACK) && isp (1, P_RBRACK))) {
    if (tk (0)->kind == T_EOF) perr ("an attribute without its end");
    if (isp (0, P_LBRACK) || isp (0, P_LPAR)) depth++;
    if (isp (0, P_RBRACK) || isp (0, P_RPAR)) depth--;
    nd_add (n, take ());
  }
  next ();
  next ();
  return n;
}
static int at_attr (long k) { return kw (k) == K_ATTR || (isp (k, P_LBRACK) && isp (k + 1, P_LBRACK)); }
static struct node *any_attribute (void) { return kw (0) == K_ATTR ? attribute () : std_attribute (); }
static void attributes (struct node *to) { while (at_attr (0)) nd_add (to, any_attribute ()); }

/* ---- expressions ---- */
static struct node *expr (void);
static struct node *assign (void);
static struct node *cast_expr (void);
static struct node *type_name (void);
static struct node *initializer (void);
static struct node *block (void);
static int starts_type (long k);

/* C++: an operator function's name (Q6, the user's 2a of 2026-12-12): the keyword operator and the operator's sign,
   one name as C++ writes it (operator+, operator[], operator(), operator++); is_opname: tk (k) is that keyword */
static int is_opname (long k) { return c_cxx && kw (k) == K_CXX && iskw (k, "operator"); }
/* C++: a conversion operator's name (Q7, the user's 2a of 2026-12-13): operator and its type, the type's specifiers and its
   *, & or && (each with its qualifiers), one name as the source spells it, a space between two tokens (operator const
   char *); csema names it by its type. conv_decl reads the type first (conv_type: its specifiers into the declaration's,
   the rest in conv_*), then the declaration from operator on: op_name takes the name there (conv_at, up to conv_end),
   and direct puts the *, & and && around the function's declarator, as for char *f () */
static struct node *decl_specs (int *flags);
static long conv_at = -1, conv_end, conv_np;
static struct node *conv_nm, *conv_ptrs[16];
static int is_convname (long k)
{
  struct tok *t = tk (k + 1);
  return is_opname (k) && t->kind == T_ID && !iskw (k + 1, "new") && !iskw (k + 1, "delete");
}
static void conv_type (struct node *specs, int *flags)
{
  long from = S->at, i, n = 0;
  struct node *s;
  unsigned char *b;
  next ();
  s = decl_specs (flags);
  i = 0;
  while (i < s->count) { nd_add (specs, s->kids[i]); i++; }
  conv_np = 0;
  while (isp (0, P_STAR) || isp (0, P_AMP) || isp (0, P_ANDAND)) {
    struct node *p = nd (isp (0, P_STAR) ? "*" : isp (0, P_AMP) ? "&" : "&&");
    int star = isp (0, P_STAR);
    if (conv_np == 16) perr ("not yet: a conversion operator's type of more than 16 *, & and &&");
    next ();
    while (kw (0) == K_QUAL) { if (!star) perr ("not yet: a qualifier after a reference's & or &&"); nd_add (p, take ()); }
    conv_ptrs[conv_np++] = p;
  }
  if (!isp (0, P_LPAR)) perr ("not yet: a conversion operator's type of that form (an array's, a function's)");
  conv_end = S->at;
  i = from;
  while (i < conv_end) { n += S->toks[i].len + (i > from); i++; }
  b = alloc (n);
  n = 0;
  i = from;
  while (i < conv_end) {
    long j = 0;
    if (i > from) b[n++] = ' ';
    while (j < S->toks[i].len) { b[n++] = S->toks[i].p[j]; j++; }
    i++;
  }
  conv_nm = nd_text (b, n);
  conv_at = from;
}
/* the declarator d of a conversion operator (its function's) with its type's *, & and && around it, the last innermost */
static struct node *conv_wrap (struct node *d)
{
  long i = conv_np;
  while (i > 0) {
    struct node *p = conv_ptrs[--i], *w = nd_text (p->text, p->len);
    long j = 0;
    nd_add (w, d);
    while (j < p->count) { nd_add (w, p->kids[j]); j++; }
    d = w;
  }
  conv_at = -1;
  return d;
}
static struct node *op_name (struct sym **sy)
{
  unsigned char *at = tk (0)->p, *b;
  char *sign = 0, *op = "operator";
  long n, i = 0, j = 0;
  struct tok *t;
  struct node *r;
  if (conv_at >= 0 && S->at == conv_at) {
    S->at = conv_end;
    r = nd_text (conv_nm->text, conv_nm->len);
    mark_off (r, at);
    if (sy) *sy = intern (r->text, r->len);
    return r;
  }
  next ();
  t = tk (0);
  if (isp (0, P_LPAR) && isp (1, P_RPAR)) { sign = "()"; next (); }
  else if (isp (0, P_LBRACK) && isp (1, P_RBRACK)) { sign = "[]"; next (); }
  else if (t->kind == T_P && (t->id == P_ARROWSTAR || (t->id < P_N && t->id != P_ELL && t->id != P_HASHHASH && t->id != P_LBRACK && t->id != P_RBRACK
           && t->id != P_LPAR && t->id != P_RPAR && t->id != P_LBRACE && t->id != P_RBRACE && t->id != P_DOT && t->id != P_QUEST
           && t->id != P_COLON && t->id != P_SEMI && t->id != P_HASH && t->id != P_AT))) sign = ptext[t->id];
  /* (Q10: operator new, operator delete, operator new[], operator delete[]: one name each, as C++ spells them) */
  else if (iskw (0, "new") || iskw (0, "delete")) {
    int arr = isp (1, P_LBRACK) && isp (2, P_RBRACK);
    sign = iskw (0, "new") ? (arr ? " new[]" : " new") : (arr ? " delete[]" : " delete");
    if (arr) { next (); next (); }
  }
  else if (t->kind == T_STR) perr ("not yet: a literal operator (operator \"\")");
  else perr ("not yet: a conversion operator named in an expression (a.operator T ())");
  next ();
  n = 8 + cstrlen (sign);
  b = alloc (n);
  while (i < 8) { b[i] = op[i]; i++; }
  while (sign[j]) { b[i++] = sign[j++]; }
  r = nd_text (b, n);
  mark_off (r, at);
  if (sy) *sy = intern (b, n);
  return r;
}

static struct node *postfix (struct node *e)
{
  for (;;) {
    if (isp (0, P_LBRACK)) { next (); e = nd2 ("[]", e, expr ()); expect (P_RBRACK); }
    else if (isp (0, P_LPAR)) {
      struct node *c = nd1 ("()", e);
      next ();
      if (!isp (0, P_RPAR)) { nd_add (c, assign ()); while (isp (0, P_COMMA)) { next (); nd_add (c, assign ()); } }
      expect (P_RPAR);
      e = c;
    }
    else if (isp (0, P_DOT) || isp (0, P_ARROW)) {
      char *k = isp (0, P_DOT) ? "." : "->";
      next ();
      /* (C++, Q10: q->~Buf (), a destructor called by hand: the member ~Buf, one name) */
      if (c_cxx && isp (0, P_TILDE) && tk (1)->kind == T_ID) {
        unsigned char *b = alloc (tk (1)->len + 1);
        long i = 0;
        b[0] = '~';
        while (i < tk (1)->len) { b[i + 1] = tk (1)->p[i]; i++; }
        next ();
        next ();
        e = nd2 (k, e, nd_text (b, i + 1));
        continue;
      }
      if (tk (0)->kind != T_ID) perr ("expected a field name");
      /* (C++, M2 Q18: q.Shape::area (), a base class's member named by its class: the member a :: node) */
      if (c_cxx && isp (1, P_SCOPE) && tk (2)->kind == T_ID && kw (2) == K_NONE) { e = nd2 (k, e, qual_node (3)); continue; }
      /* (C++: a.operator+ (b), an operator function named on its object) */
      e = nd2 (k, e, is_opname (0) ? op_name (0) : take ());
    }
    else if (isp (0, P_INC)) { next (); e = nd1 ("post ++", e); }
    else if (isp (0, P_DEC)) { next (); e = nd1 ("post --", e); }
    else return e;
  }
}
static struct node *call_args (char *kind);
static struct node *primary (void)
{
  struct tok *t = tk (0);
  int k = kw (0);
  if (t->kind == T_NUM || t->kind == T_CHR) return take ();
  if (t->kind == T_STR) return string_lit ();
  if (isp (0, P_LPAR)) {
    struct node *e;
    next ();
    if (isp (0, P_LBRACE)) { e = nd1 ("stmt expr", block ()); expect (P_RPAR); return e; }
    e = expr ();
    expect (P_RPAR);
    mark_paren (e);
    return e;
  }
  if (k == K_GENERIC) {
    struct node *g = nd ("_Generic");
    next ();
    expect (P_LPAR);
    nd_add (g, assign ());
    while (isp (0, P_COMMA)) {
      struct node *a = nd ("assoc");
      next ();
      if (kw (0) == K_DEFAULT) nd_add (a, take ()); else nd_add (a, type_name ());
      expect (P_COLON);
      nd_add (a, assign ());
      nd_add (g, a);
    }
    expect (P_RPAR);
    return g;
  }
  if (k == K_OFFSETOF) {
    struct node *o = nd ("__builtin_offsetof");
    next ();
    expect (P_LPAR);
    nd_add (o, type_name ());
    expect (P_COMMA);
    if (tk (0)->kind != T_ID) perr ("expected a field name");
    nd_add (o, take ());
    for (;;) {
      if (isp (0, P_DOT)) { next (); if (tk (0)->kind != T_ID) perr ("expected a field name"); nd_add (o, nd1 (".", take ())); }
      else if (isp (0, P_LBRACK)) { next (); nd_add (o, nd1 ("[]", expr ())); expect (P_RBRACK); }
      else break;
    }
    expect (P_RPAR);
    return o;
  }
  if (k == K_VAARG || k == K_CONVERT) {
    struct node *v = nd (k == K_VAARG ? "__builtin_va_arg" : "__builtin_convertvector");
    next ();
    expect (P_LPAR);
    nd_add (v, assign ());
    expect (P_COMMA);
    nd_add (v, type_name ());
    expect (P_RPAR);
    return v;
  }
  if (k == K_TYPESCOMPAT) {
    struct node *v = nd ("__builtin_types_compatible_p");
    next ();
    expect (P_LPAR);
    nd_add (v, type_name ());
    expect (P_COMMA);
    nd_add (v, type_name ());
    expect (P_RPAR);
    return v;
  }
  /* C++ (Q9): a qualified name, io::put, ::put (the node ::); a qualified type's T (args) the node construct */
  if (c_cxx && qual_len (0)) {
    long qn = qual_len (0);
    struct sym *q = qual_sym (0, qn);
    if (q && q->qty && isp (qn, P_LBRACE)) {
      /* (C++, Q16: T { items }, a qualified type's value of its items: C's compound literal) */
      struct node *ty = nd ("type"), *sp = nd ("specs");
      nd_add (sp, qual_node (qn));
      nd_add (ty, sp);
      return nd2 ("compound literal", ty, initializer ());
    }
    if (q && q->qty && isp (qn, P_LPAR)) {
      struct node *c = nd ("construct"), *ty = nd ("type"), *sp = nd ("specs");
      nd_add (sp, qual_node (qn));
      nd_add (ty, sp);
      nd_add (c, ty);
      nd_add (c, call_args ("args"));
      return c;
    }
    return qual_node (qn);
  }
  /* C++: T (args), a value of type T built from its arguments (a functional cast, a temporary of a
     class): the node construct holding the type and the args (before a name's own case, which took it) */
  if (c_cxx && t->kind == T_ID && k == K_NONE && t->sym->istype && isp (1, P_LPAR)) {
    struct node *c = nd ("construct"), *ty = nd ("type"), *sp = nd ("specs");
    if (t->sym->istype == 2) { struct node *g = tok_node (t->sym->tag); nd_add (g, take ()); nd_add (sp, g); }
    else nd_add (sp, take ());
    nd_add (ty, sp);
    nd_add (c, ty);
    nd_add (c, call_args ("args"));
    return c;
  }
  /* C++ (Q16): T { items }, a value of the type T built from its items (list-initialization, Iter { head }): C's compound
     literal (T) { items } */
  if (c_cxx && t->kind == T_ID && k == K_NONE && t->sym->istype && isp (1, P_LBRACE)) {
    struct node *ty = nd ("type"), *sp = nd ("specs");
    if (t->sym->istype == 2) { struct node *g = tok_node (t->sym->tag); nd_add (g, take ()); nd_add (sp, g); }
    else nd_add (sp, take ());
    nd_add (ty, sp);
    return nd2 ("compound literal", ty, initializer ());
  }
  /* C++: the functional cast of a type's keyword, int (d), long (x): the node construct as for a typedef's name (csema:
     C's cast (int) d, Q11) */
  if (c_cxx && (k == K_TYPE || (k == K_CXX && (iskw (0, "wchar_t") || iskw (0, "char16_t") || iskw (0, "char32_t")))) && isp (1, P_LPAR)) {
    struct node *c = nd ("construct"), *ty = nd ("type"), *sp = nd ("specs");
    nd_add (sp, take ());
    nd_add (ty, sp);
    nd_add (c, ty);
    nd_add (c, call_args ("args"));
    return c;
  }
  /* C++ (Q11, the user's (b)): static_cast<T> (x), const_cast<T> (x), reinterpret_cast<T> (x): the nodes static cast, const
     cast, reinterpret cast, holding the type and the value as C's cast does; dynamic_cast<T> (x) the node dynamic cast (Q23) */
  if (k == K_CXX && (iskw (0, "static_cast") || iskw (0, "const_cast") || iskw (0, "reinterpret_cast") || iskw (0, "dynamic_cast"))) {
    struct node *c = nd (iskw (0, "static_cast") ? "static cast" : iskw (0, "const_cast") ? "const cast" : iskw (0, "dynamic_cast") ? "dynamic cast" : "reinterpret cast");
    next ();
    expect (P_LT);
    nd_add (c, type_name ());
    expect (P_GT);
    expect (P_LPAR);
    nd_add (c, expr ());
    expect (P_RPAR);
    return c;
  }
  /* C++ (Q23): typeid (T) and typeid (x): the node typeid holding the node type or the value */
  if (k == K_CXX && iskw (0, "typeid")) {
    struct node *c = nd ("typeid");
    next ();
    expect (P_LPAR);
    nd_add (c, starts_type (0) ? type_name () : expr ());
    expect (P_RPAR);
    return c;
  }
  if (t->kind == T_ID && k == K_NONE) return take ();
  /* C++: operator+ (a, b), an operator function called by its name (Q6) */
  if (is_opname (0)) return op_name (0);
  /* C++'s this: a leaf */
  if (k == K_CXX && same (t->p, t->len, "this")) return take ();
  /* C++'s true, false, nullptr: the leaves C23's are (csema: bool's 1 and 0, void *'s 0) */
  if (k == K_CXX && (same (t->p, t->len, "true") || same (t->p, t->len, "false") || same (t->p, t->len, "nullptr"))) return take ();
  perr ("expected an expression");
  return 0;
}
static struct node *new_delete (void);
static struct node *unary (void)
{
  struct tok *t = tk (0);
  int k = kw (0);
  if (t->kind == T_P) {
    char *op = 0;
    if (t->id == P_INC || t->id == P_DEC) { op = t->id == P_INC ? "++" : "--"; next (); return nd1 (op, unary ()); }
    if (t->id == P_AMP) op = "&";
    else if (t->id == P_STAR) op = "*";
    else if (t->id == P_PLUS) op = "+";
    else if (t->id == P_MINUS) op = "-";
    else if (t->id == P_TILDE) op = "~";
    else if (t->id == P_NOT) op = "!";
    else if (t->id == P_ANDAND) { next (); if (tk (0)->kind != T_ID) perr ("expected a label"); return nd1 ("&&", take ()); }
    if (op) { next (); return nd1 (op, cast_expr ()); }
  }
  if (k == K_SIZEOF) {
    struct node *s = nd_text (t->p, t->len);
    next ();
    if (isp (0, P_LPAR) && starts_type (1)) {
      struct node *ty;
      next ();
      ty = type_name ();
      expect (P_RPAR);
      if (isp (0, P_LBRACE)) { nd_add (s, postfix (nd2 ("compound literal", ty, initializer ()))); return s; }
      nd_add (s, ty);
      return s;
    }
    nd_add (s, unary ());
    return s;
  }
  if (c_cxx && ((k == K_CXX && (iskw (0, "new") || iskw (0, "delete"))) || (isp (0, P_SCOPE) && kw (1) == K_CXX && (iskw (1, "new") || iskw (1, "delete")))))
    return new_delete ();
  if (k == K_EXT) { next (); return nd1 ("__extension__", cast_expr ()); }
  if (k == K_REAL) { struct node *s = nd_text (t->p, t->len); next (); nd_add (s, cast_expr ()); return s; }
  return postfix (primary ());
}
static struct node *cast_expr (void)
{
  if (isp (0, P_LPAR) && starts_type (1)) {
    struct node *ty;
    next ();
    ty = type_name ();
    expect (P_RPAR);
    if (isp (0, P_LBRACE)) return postfix (nd2 ("compound literal", ty, initializer ()));
    return nd2 ("cast", ty, cast_expr ());
  }
  return unary ();
}
static int binprec (long k)
{
  struct tok *t = tk (k);
  if (t->kind != T_P) return 0;
  switch (t->id) {
  case P_OROR: return 1;
  case P_ANDAND: return 2;
  case P_OR: return 3;
  case P_XOR: return 4;
  case P_AMP: return 5;
  case P_EQ: case P_NE: return 6;
  case P_LT: case P_GT: case P_LE: case P_GE: return 7;
  case P_SHL: case P_SHR: return 8;
  case P_PLUS: case P_MINUS: return 9;
  case P_STAR: case P_DIV: case P_MOD: return 10;
  }
  return 0;
}
static struct node *binary (int min)
{
  struct node *l = cast_expr ();
  for (;;) {
    int p = binprec (0);
    struct node *n;
    if (p == 0 || p < min) return l;
    n = nd (ptext[tk (0)->id]);
    next ();
    nd_add (n, l);
    nd_add (n, binary (p + 1));
    l = n;
  }
}
static struct node *cond (void)
{
  struct node *c = binary (1);
  if (!isp (0, P_QUEST)) return c;
  next ();
  if (isp (0, P_COLON)) { next (); return nd2 ("?:", c, cond ()); }
  {
    struct node *n = nd1 ("?", c);
    nd_add (n, expr ());
    expect (P_COLON);
    nd_add (n, cond ());
    return n;
  }
}
static int assignop (long k)
{
  struct tok *t = tk (k);
  if (t->kind != T_P) return 0;
  switch (t->id) {
  case P_ASSIGN: case P_MULEQ: case P_DIVEQ: case P_MODEQ: case P_ADDEQ: case P_SUBEQ:
  case P_SHLEQ: case P_SHREQ: case P_ANDEQ: case P_XOREQ: case P_OREQ: return 1;
  }
  return 0;
}
static struct node *assign (void)
{
  struct node *l = cond ();
  if (assignop (0)) {
    struct node *n = nd (ptext[tk (0)->id]);
    next ();
    nd_add (n, l);
    nd_add (n, assign ());
    return n;
  }
  return l;
}
static struct node *expr (void)
{
  struct node *e = assign ();
  while (isp (0, P_COMMA)) { next (); e = nd2 (",", e, assign ()); }
  return e;
}

/* ---- declarations ---- */
struct dinfo { struct sym *name; struct sym **params; long nparams; int func; };
static struct node *declarator (struct dinfo *dinf, int abstract);
static struct node *decl_specs (int *flags);
static struct node *struct_body (void);

/* whether token k begins a type (a cast's, sizeof's, a parameter's) */
static int starts_type (long k)
{
  int c = kw (k);
  if (c == K_QUAL || c == K_TYPE || c == K_STRUCT || c == K_ENUM || c == K_TYPEOF || c == K_ATOMIC || c == K_BITINT
      || c == K_ALIGNAS || c == K_ATTR) return 1;
  if (c == K_EXT) return starts_type (k + 1);
  if (c == K_CXX && (iskw (k, "decltype") || iskw (k, "__decltype") || iskw (k, "wchar_t") || iskw (k, "char16_t") || iskw (k, "char32_t") || iskw (k, "class"))) return 1;
  return is_typename (k) || is_qtype (k);
}
/* C++ (Q13): a class's name and :: and a name at k, S::x: a static member's, an expression (no class has types yet, Q16) */
static int cls_member_at (long k)
{
  return c_cxx && is_typename (k) && isp (k + 1, P_SCOPE) && tk (k + 2)->kind == T_ID && kw (k + 2) == K_NONE && !is_qtype (k);
}
static int starts_decl (long k)
{
  int c = kw (k);
  if (c == K_STORAGE || c == K_TYPEDEF || c == K_FUNC || c == K_STATICASSERT || at_attr (k)) return 1;
  return starts_type (k);
}
#define F_TYPEDEF 1
#define F_TYPE 2
static void cxx_tag (struct tok *kwt, struct tok *name);
static struct tok *cxx_class;   /* C++: the class whose body is being parsed (its tag's token) */
static int cxx_expl;            /* C++: the constructor being read is explicit */
static int cxx_vspec;           /* C++ (M2 Q19): override (1) and final (2) after the method's parameters read now */
static int cxx_cexp;            /* C++ (Q17's follow-ups): the constructor being read is constexpr */
static int cxx_vdtor;           /* C++ (M2 Q20): the destructor being read is declared virtual */
static struct node *enum_spec (void)
{
  struct node *n = nd_text (tk (0)->p, tk (0)->len);
  struct tok *kwt = tk (0);
  int scoped = 0;
  next ();
  /* (C++: enum class E, enum struct E, a scoped enum (Q14): the leaf class first; its constants are not names of
     the enclosing scope, so they are not bound there) */
  if (c_cxx && (iskw (0, "class") || iskw (0, "struct"))) { nd_add (n, nd ("class")); next (); scoped = 1; }
  attributes (n);
  if (tk (0)->kind == T_ID && kw (0) == K_NONE) { struct tok *nm = tk (0); nd_add (n, take ()); cxx_tag (kwt, nm); }
  attributes (n);
  if (isp (0, P_COLON)) {
    int f = 0;
    struct node *b = nd (":");
    next ();
    nd_add (b, decl_specs (&f));
    nd_add (n, b);
  }
  if (isp (0, P_LBRACE)) {
    struct node *b = nd ("{");
    next ();
    while (!isp (0, P_RBRACE)) {
      struct node *e = nd ("enumerator");
      if (tk (0)->kind != T_ID) perr ("expected an enumerator");
      if (!scoped) bind_sym (tk (0)->sym, 0);
      nd_add (e, take ());
      attributes (e);
      if (isp (0, P_ASSIGN)) { next (); nd_add (e, nd1 ("=", cond ())); }
      nd_add (b, e);
      if (!isp (0, P_COMMA)) break;
      next ();
    }
    expect (P_RBRACE);
    nd_add (n, b);
    attributes (n);
  }
  return n;
}
/* C++: a tag defined or declared alone (struct S { ... }, struct S;, enum E : T) is a type by its
   name, S, in its scope; an ordinary name declared in that scope (a function, a variable) hides it */
static void cxx_tag (struct tok *kwt, struct tok *name)
{
  struct sym *y = name->sym;
  if (!c_cxx) return;
  /* (M2 Q20: struct Leaf final : Mid, struct Leaf final {) */
  int fin = tk (0)->kind == T_ID && kw (0) == K_NONE && same (tk (0)->p, tk (0)->len, "final") && (isp (1, P_LBRACE) || isp (1, P_COLON));
  if (!(isp (0, P_LBRACE) || isp (0, P_SEMI) || isp (0, P_COLON) || fin)) return;
  if (y->decl && y->istype == 0 && y->level == S->level) return;
  y->tag = kwt;
  bind_sym (y, 2);
}
/* C++ (Q16): the names of the classes and namespaces c is in, and its own, bound again in a scope of their own (the
   outermost first), as after a qualified declarator's name; the undo mark of that scope */
static long cls_reopen (struct cns *c)
{
  struct cns *chain[64];
  long nc = 0, mark = scope_in ();
  while (c && nc < 64) { chain[nc++] = c; c = c->up; }
  while (nc > 0) {
    struct cns *x = chain[--nc];
    long j = 0;
    ns_bind_all (x, 0);
    while (j < x->ndirs) { ns_bind_all (x->dirs[j], 0); j++; }
  }
  return mark;
}
static int cxx_friend;          /* C++ (Q16): a friend declaration is read: its class's name is not the class's own */
static struct node *struct_spec (void)
{
  struct node *n = nd_text (tk (0)->p, tk (0)->len);
  struct tok *kwt = tk (0);
  struct cns *qc = 0;
  next ();
  attributes (n);
  struct tok *nm = 0;
  if (c_cxx && tk (0)->kind == T_ID && kw (0) == K_NONE && isp (1, P_SCOPE) && qual_len (0)) {
    /* (C++, Q16: struct List::Iter { ... }, a nested class defined outside its class (or named by its full name): the
       node :: of its parts as its tag; its body read in its class's scope) */
    long qn = qual_len (0), i = 0;
    struct cns *c;
    c = ns_find (tk (0)->sym);
    i = 2;
    while (c && i < qn - 1) { c = ns_child (c, tk (i)->sym); i += 2; }
    if (!c) perr ("not yet: a qualified class name whose class or namespace is not known");
    nm = tk (qn - 1);
    nd_add (n, qual_node (qn));
    qc = c;
  } else if (tk (0)->kind == T_ID && kw (0) == K_NONE) { nm = tk (0); nd_add (n, take ()); if (!cxx_friend) cxx_tag (kwt, nm); }
  attributes (n);
  /* (C++, M2 Q20: struct Leaf final : Mid, a class no class may derive from: the node final class, csema's check only) */
  if (c_cxx && nm && tk (0)->kind == T_ID && kw (0) == K_NONE && same (tk (0)->p, tk (0)->len, "final") && (isp (1, P_COLON) || isp (1, P_LBRACE))) {
    next ();
    nd_add (n, nd1 ("final class", nd ("final")));
  }
  /* (C++, M2 Q18: struct Square : Shape { ... }, a base class: the node base holding its name (qualified: its :: node);
     Q24 (a): a private or protected base, the leaf private or protected first (a class's base is private by default);
     Q21 (a): several bases, struct Square : Shape, Named, a node base for each, in their order;
     Q22 (batch 3, 12-29's Q1): a virtual base, the leaf virtual first, before private or protected: base / virtual / B) */
  if (c_cxx && nm && isp (0, P_COLON)) {
    int isclass = kwt->len == 5;
    next ();
    for (;;) {
      struct node *b = nd ("base");
      char *acc = isclass ? "private" : 0;
      int virt = 0;
      if (iskw (0, "virtual")) { virt = 1; next (); }
      if (iskw (0, "public")) { acc = 0; next (); }
      else if (iskw (0, "protected") || iskw (0, "private")) { acc = iskw (0, "private") ? "private" : "protected"; next (); }
      if (iskw (0, "virtual")) { if (virt) perr ("virtual named twice for a base class"); virt = 1; next (); }
      if (virt) nd_add (b, nd ("virtual"));
      if (acc) nd_add (b, nd (acc));
      if (tk (0)->kind != T_ID || kw (0) != K_NONE) perr ("expected a base class's name");
      if (isp (1, P_SCOPE) && qual_len (0)) nd_add (b, qual_node (qual_len (0)));
      else nd_add (b, take ());
      if (isp (0, P_LT)) perr ("not yet: a template as a base class");
      nd_add (n, b);
      if (!isp (0, P_COMMA)) break;
      next ();
    }
    if (!isp (0, P_LBRACE)) perr ("expected { after a base class");
  }
  if (isp (0, P_LBRACE)) {
    struct tok *outer = cxx_class;
    struct cns *onsc = S->nsc, *own = 0;
    int olvl = S->nslevel;
    long mark = -1;
    /* (C++, Q16: a named class at a namespace's or a class's scope is a scope of its own, as a namespace's: its nested
       classes, enums, member types and enumerators are its names (List::Node), seen inside it and in its members'
       definitions outside it, not after it) */
    if (c_cxx && nm && (qc || (S->nsc && S->level == S->nslevel))) {
      struct sym *q = ns_qsym (qc ? qc : S->nsc, nm->sym);
      if (!q->ns) {
        struct cns *c = alloc (sizeof (struct cns));
        c->full = q;
        c->up = qc ? qc : S->nsc;
        q->ns = c;
      }
      own = q->ns;
      if (qc) mark = cls_reopen (qc);
      if (mark < 0) mark = scope_in (); else scope_in ();
      S->nsc = own;
      S->nslevel = S->level;
      ns_bind_all (own, 0);
    }
    cxx_class = nm;
    nd_add (n, struct_body ());
    cxx_class = outer;
    if (own) {
      if (qc) S->level--;
      scope_out (mark);
      S->nsc = onsc;
      S->nslevel = olvl;
    }
    mark_off (n, tk (0 - 1)->p);
    attributes (n);
  }
  return n;
}
static struct node *decl_specs (int *flags)
{
  struct node *s = nd ("specs");
  for (;;) {
    int c = kw (0);
    struct tok *t = tk (0);
    if (c == K_TYPEDEF) { *flags |= F_TYPEDEF; nd_add (s, take ()); }
    else if (c == K_STORAGE || c == K_QUAL || c == K_FUNC) nd_add (s, take ());
    else if (c == K_TYPE) { *flags |= F_TYPE; nd_add (s, take ()); }
    else if (c == K_ATOMIC) {
      if (isp (1, P_LPAR)) {
        struct node *a = nd_text (t->p, t->len);
        next (); next ();
        nd_add (a, type_name ());
        expect (P_RPAR);
        nd_add (s, a);
        *flags |= F_TYPE;
      } else nd_add (s, take ());
    }
    else if (c == K_STRUCT) { *flags |= F_TYPE; nd_add (s, struct_spec ()); }
    /* (C++: class, a struct whose members are private until a label says otherwise, Q15) */
    else if (c == K_CXX && iskw (0, "class")) { *flags |= F_TYPE; nd_add (s, struct_spec ()); }
    else if (c == K_ENUM) { *flags |= F_TYPE; nd_add (s, enum_spec ()); }
    else if (at_attr (0)) nd_add (s, any_attribute ());
    else if (c == K_EXT) nd_add (s, take ());
    else if (c == K_CXX && (iskw (0, "decltype") || iskw (0, "__decltype"))) {
      /* (C++: decltype (e), the node decltype holding e) */
      struct node *a = nd ("decltype");
      next ();
      expect (P_LPAR);
      nd_add (a, expr ());
      expect (P_RPAR);
      nd_add (s, a);
      *flags |= F_TYPE;
    }
    else if (c == K_TYPEOF || c == K_ALIGNAS || c == K_BITINT) {
      struct node *a = nd_text (t->p, t->len);
      next ();
      expect (P_LPAR);
      if (c != K_BITINT && starts_type (0)) nd_add (a, type_name ()); else nd_add (a, expr ());
      expect (P_RPAR);
      nd_add (s, a);
      if (c != K_ALIGNAS) *flags |= F_TYPE;
    }
    else if (c == K_CXX && (iskw (0, "wchar_t") || iskw (0, "char16_t") || iskw (0, "char32_t"))) { *flags |= F_TYPE; nd_add (s, take ()); }
    /* (C++, M2 Q19: virtual before a method in its class, the specifier virtual) */
    else if (c == K_CXX && c_cxx && cxx_class && iskw (0, "virtual")) nd_add (s, take ());
    else if (c_cxx && !(*flags & F_TYPE) && is_qtype (0)) {
      /* (C++, Q9: a type by its qualified name, io::Buf, std::size_t: the node ::) */
      *flags |= F_TYPE;
      nd_add (s, qual_node (is_qtype (0)));
    }
    else if (c == K_NONE && t->kind == T_ID && t->sym->istype == 2 && !(*flags & F_TYPE)) {
      /* (C++: a tag's name alone is struct S, as C's tree has it) */
      struct node *g = tok_node (t->sym->tag);
      *flags |= F_TYPE;
      nd_add (g, take ());
      nd_add (s, g);
    }
    else if (c == K_NONE && t->kind == T_ID && t->sym->istype && !(*flags & F_TYPE)) { *flags |= F_TYPE; nd_add (s, take ()); }
    else return s;
  }
}
/* a parameter list, after its (: the parameters, their names in dinf */
static void params (struct node *f, struct dinfo *dinf)
{
  long mark = scope_in ();
  struct sym *names[256];
  long nn = 0;
  if (c_cxx && isp (0, P_RPAR)) {
    /* C++'s f (): no parameters, C's f (void) */
    nd_add (f, nd1 ("param", nd1 ("specs", nd ("void"))));
  } else if (!c_cxx && tk (0)->kind == T_ID && kw (0) == K_NONE && !tk (0)->sym->istype && (isp (1, P_COMMA) || isp (1, P_RPAR))) {
    /* an identifier list (K&R) */
    for (;;) {
      if (nn < 256) names[nn++] = tk (0)->sym;
      nd_add (f, take ());
      if (!isp (0, P_COMMA)) break;
      next ();
      if (tk (0)->kind != T_ID) perr ("expected a parameter name");
    }
  } else if (!isp (0, P_RPAR)) {
    for (;;) {
      if (isp (0, P_ELL)) { nd_add (f, take ()); break; }
      {
        int fl = 0;
        struct dinfo d;
        struct node *p = nd ("param");
        d.name = 0; d.params = 0; d.nparams = 0; d.func = 0;
        nd_add (p, decl_specs (&fl));
        if (!isp (0, P_COMMA) && !isp (0, P_RPAR)) nd_add (p, declarator (&d, 2));
        attributes (p);
        /* C++'s default argument, int by = 10: the node default holding its value, last (Q12) */
        if (c_cxx && isp (0, P_ASSIGN)) { next (); nd_add (p, nd1 ("default", initializer ())); }
        if (d.name) { bind_sym (d.name, 0); if (nn < 256) names[nn++] = d.name; }
        nd_add (f, p);
      }
      if (!isp (0, P_COMMA)) break;
      next ();
    }
  }
  scope_out (mark);
  if (dinf && !dinf->func) {
    long i = 0;
    dinf->func = 1;
    dinf->params = alloc ((nn + 1) * sizeof (struct sym *));
    while (i < nn) { dinf->params[i] = names[i]; i++; }
    dinf->nparams = nn;
  }
}
/* abstract: 0 a name, 1 none, 2 either */
/* C++'s noexcept, noexcept (e) and throw (...) after a function's parameters (glibc's
   __THROW): kept nowhere yet, as nothing throws before M4's exceptions */
static void exception_spec (void)
{
  struct tok *t = tk (0);
  if (kw (0) != K_CXX || !(same (t->p, t->len, "noexcept") || same (t->p, t->len, "throw"))) return;
  next ();
  if (isp (0, P_LPAR)) {
    long depth = 0;
    for (;;) {
      if (tk (0)->kind == T_EOF) perr ("a noexcept without its )");
      if (isp (0, P_LPAR)) depth++;
      if (isp (0, P_RPAR)) { depth--; if (depth == 0) { next (); return; } }
      next ();
    }
  }
}
static struct node *direct (struct dinfo *dinf, int abstract)
{
  struct node *d = 0;
  int named = 0, isop = 0, isconv = 0;
  if (c_cxx && tk (0)->kind == T_ID && isp (1, P_SCOPE) && tk (2)->kind == T_ID && abstract != 1) {
    /* C++: S::name, a member defined outside its class (the node :: holding S and name; S::operator+ too); io::put,
       io::Buf::size, a namespace's (Q9): the node :: holding each part */
    unsigned char *at = tk (0)->p;
    struct sym *qs[64];
    long nq = 0;
    d = nd ("::");
    for (;;) {
      if (nq < 64) qs[nq++] = tk (0)->sym;
      nd_add (d, take ());
      next ();
      if (!(tk (0)->kind == T_ID && kw (0) == K_NONE && isp (1, P_SCOPE) && tk (2)->kind == T_ID)) break;
    }
    if (is_opname (0)) { isconv = S->at == conv_at; nd_add (d, op_name (&dinf->name)); isop = 1; }
    else { dinf->name = tk (0)->sym; nd_add (d, take ()); }
    mark_off (d, at);
    named = 1;
    /* (Q9: after a name of a namespace's, io::put, its namespace's names seen, and those of the ones around it: the
       parameters' and the body's (a scope of its own, until the declaration ends, externals)) */
    if (S->nsc && S->level == S->nslevel && S->qmark < 0) {
      struct cns *c = ns_find (qs[0]), *chain[64];
      long i = 1, nc = 0;
      while (c && i < nq) { struct cns *x = ns_child (c, qs[i]); if (!x) break; c = x; i++; }
      if (c) {
        S->qmark = scope_in ();
        while (c && nc < 64) { chain[nc++] = c; c = c->up; }
        while (nc > 0) {
          struct cns *x = chain[--nc];
          long j = 0;
          ns_bind_all (x, 0);
          while (j < x->ndirs) { ns_bind_all (x->dirs[j], 0); j++; }
        }
      }
    }
  } else if (is_opname (0) && abstract != 1) {
    /* C++: operator+, an operator function's name (Q6), operator bool a conversion operator's (Q7) */
    isconv = S->at == conv_at;
    d = op_name (&dinf->name);
    named = 1;
    isop = 1;
  } else if (tk (0)->kind == T_ID && kw (0) == K_NONE && abstract != 1) {
    unsigned char *at = tk (0)->p;
    dinf->name = tk (0)->sym;
    d = take ();
    mark_off (d, at);
    named = 1;
    /* (C23's attributes of the name, before its [] or (): x [[...]]: the name, then them; GnuTLS's crau.h,
       struct crau_context_stack_st *stack [[__maybe_unused__]]) */
    if (isp (0, P_LBRACK) && isp (1, P_LBRACK)) {
      struct node *a = nd1 ("name [[]]", d);
      while (isp (0, P_LBRACK) && isp (1, P_LBRACK)) nd_add (a, std_attribute ());
      d = a;
    }
  } else if (isp (0, P_LPAR) && !S->newtype && (abstract == 0 || isp (1, P_STAR) || isp (1, P_LPAR) || isp (1, P_LBRACK) || kw (1) == K_ATTR
                                 || (abstract == 2 && tk (1)->kind == T_ID && kw (1) == K_NONE && !tk (1)->sym->istype))) {
    struct node *p = 0;
    next ();
    if (kw (0) == K_ATTR) { p = nd ("( )"); attributes (p); }
    d = declarator (dinf, abstract);
    expect (P_RPAR);
    if (nd_leaf (d) && !nd_is (d, "?") && !p) named = 1;
    if (p) { nd_add (p, d); d = p; }
  } else {
    if (abstract == 0) perr ("expected a declarator");
    d = nd ("?");
  }
  for (;;) {
    /* C++: T x (3) is x with its constructor's arguments, not a function (decl_rest takes them) */
    if (c_cxx && named && !isop && abstract == 0 && isp (0, P_LPAR) && !isp (1, P_RPAR) && !isp (1, P_ELL) && !starts_decl (1)) return d;
    if (isp (0, P_LBRACK)) {
      struct node *a = nd1 ("[]", d);
      next ();
      while (kw (0) == K_QUAL || kw (0) == K_STORAGE || kw (0) == K_ATTR) { if (kw (0) == K_ATTR) nd_add (a, attribute ()); else nd_add (a, take ()); }
      if (isp (0, P_STAR) && isp (1, P_RBRACK)) nd_add (a, take ());
      else if (!isp (0, P_RBRACK)) nd_add (a, assign ());
      expect (P_RBRACK);
      d = a;
    } else if (isp (0, P_LPAR) && !S->newtype) {
      struct node *f = nd1 ("()", d);
      next ();
      params (f, named ? dinf : 0);
      expect (P_RPAR);
      /* C++: a method's const after its parameters: the node () const */
      while (c_cxx && kw (0) == K_QUAL) {
        if (same (tk (0)->p, tk (0)->len, "const")) { f->text = (unsigned char *) "() const"; f->len = 8; }
        else perr ("not yet: a volatile method");
        next ();
      }
      if (c_cxx && (isp (0, P_AMP) || isp (0, P_ANDAND))) perr ("not yet: a method's & or && (question 4)");
      if (c_cxx) exception_spec ();
      /* (C++, M2 Q19: override and final after a method's parameters: marks in its specifiers, decl_rest's) */
      while (c_cxx && cxx_class && tk (0)->kind == T_ID && kw (0) == K_NONE
             && (same (tk (0)->p, tk (0)->len, "override") || same (tk (0)->p, tk (0)->len, "final"))) {
        cxx_vspec |= same (tk (0)->p, tk (0)->len, "override") ? 1 : 2;
        next ();
      }
      /* C++'s trailing return type, auto f (int v) -> int: the node -> last under (), holding the node type (Q17) */
      if (c_cxx && isp (0, P_ARROW)) {
        int tf = 0;
        struct dinfo td;
        struct node *ty = nd ("type");
        td.name = 0; td.params = 0; td.nparams = 0; td.func = 0;
        next ();
        nd_add (ty, decl_specs (&tf));
        if (isp (0, P_STAR) || isp (0, P_AMP) || isp (0, P_ANDAND) || isp (0, P_LPAR) || isp (0, P_LBRACK)) nd_add (ty, declarator (&td, 1));
        nd_add (f, nd1 ("->", ty));
      }
      d = f;
      named = 0;
    } else return isconv ? conv_wrap (d) : d;
  }
}
static struct node *declarator (struct dinfo *dinf, int abstract)
{
  if (isp (0, P_STAR)) {
    struct node *p = nd ("*"), *q = nd ("q"), *in;
    long i = 0;
    next ();
    while (kw (0) == K_QUAL || kw (0) == K_ATTR || kw (0) == K_ATOMIC) { if (kw (0) == K_ATTR) nd_add (q, attribute ()); else nd_add (q, take ()); }
    in = declarator (dinf, abstract);
    nd_add (p, in);
    while (i < q->count) { nd_add (p, q->kids[i]); i++; }
    return p;
  }
  /* C++: a reference, T & (the node &) or T && (&&), its declarator under it (question 4) */
  if (c_cxx && (isp (0, P_AMP) || isp (0, P_ANDAND))) {
    struct node *p = nd (isp (0, P_AMP) ? "&" : "&&");
    next ();
    if (kw (0) == K_ATTR || kw (0) == K_QUAL) perr ("not yet: an attribute or a qualifier after a reference's & or &&");
    nd_add (p, declarator (dinf, abstract));
    return p;
  }
  return direct (dinf, abstract);
}
static struct node *type_name (void)
{
  int f = 0;
  struct dinfo d;
  struct node *t = nd ("type");
  d.name = 0; d.params = 0; d.nparams = 0; d.func = 0;
  nd_add (t, decl_specs (&f));
  if (!isp (0, P_RPAR) && !isp (0, P_COMMA) && !isp (0, P_COLON)) nd_add (t, declarator (&d, 1));
  return t;
}
/* C++ (Q10): new T, new T (args), new T { items }, new T[n] ..., new (args) T ... (the node new: the node placement
   holding args first if any, then the node type, then the node () holding the arguments or the node {}), and
   delete e, delete[] e (the nodes delete and delete []) */
static struct node *new_delete (void)
{
  unsigned char *at = tk (0)->p;
  struct node *n;
  if (isp (0, P_SCOPE)) perr ("not yet: ::new and ::delete (the global operator new or delete named)");
  if (iskw (0, "delete")) {
    next ();
    if (isp (0, P_LBRACK) && isp (1, P_RBRACK)) { next (); next (); n = nd ("delete []"); }
    else n = nd ("delete");
    nd_add (n, cast_expr ());
    mark_off (n, at);
    return n;
  }
  next ();
  n = nd ("new");
  if (isp (0, P_LPAR) && !starts_type (1)) {
    struct node *p = nd ("placement");
    next ();
    while (!isp (0, P_RPAR)) { nd_add (p, assign ()); if (!isp (0, P_RPAR)) expect (P_COMMA); }
    next ();
    nd_add (n, p);
  }
  if (isp (0, P_LPAR)) {
    /* (new (T): the type in parentheses, a declarator's () there too) */
    next ();
    nd_add (n, type_name ());
    expect (P_RPAR);
  } else {
    int f = 0;
    struct dinfo d;
    struct node *t = nd ("type");
    d.name = 0; d.params = 0; d.nparams = 0; d.func = 0;
    nd_add (t, decl_specs (&f));
    if (isp (0, P_STAR) || isp (0, P_LBRACK) || isp (0, P_AMP) || isp (0, P_ANDAND)) {
      S->newtype++;
      nd_add (t, declarator (&d, 1));
      S->newtype--;
    }
    nd_add (n, t);
  }
  if (isp (0, P_LPAR)) {
    struct node *a = nd ("()");
    next ();
    while (!isp (0, P_RPAR)) { nd_add (a, assign ()); if (!isp (0, P_RPAR)) expect (P_COMMA); }
    next ();
    nd_add (n, a);
  } else if (isp (0, P_LBRACE)) nd_add (n, initializer ());
  mark_off (n, at);
  return n;
}
static struct node *initializer (void)
{
  struct node *l;
  if (!isp (0, P_LBRACE)) return assign ();
  l = nd ("{}");
  next ();
  while (!isp (0, P_RBRACE)) {
    if (isp (0, P_DOT) || isp (0, P_LBRACK) || (tk (0)->kind == T_ID && isp (1, P_COLON))) {
      struct node *d = nd ("designated");
      if (tk (0)->kind == T_ID) { nd_add (d, nd1 (".", take ())); next (); }
      else {
        while (isp (0, P_DOT) || isp (0, P_LBRACK)) {
          if (isp (0, P_DOT)) { next (); if (tk (0)->kind != T_ID) perr ("expected a field name"); nd_add (d, nd1 (".", take ())); }
          else {
            struct node *lo;
            next ();
            lo = cond ();
            if (isp (0, P_ELL)) { next (); nd_add (d, nd2 ("[...]", lo, cond ())); } else nd_add (d, nd1 ("[]", lo));
            expect (P_RBRACK);
          }
        }
        if (isp (0, P_ASSIGN)) next ();
      }
      nd_add (d, initializer ());
      nd_add (l, d);
    } else nd_add (l, initializer ());
    if (!isp (0, P_COMMA)) break;
    next ();
  }
  expect (P_RBRACE);
  return l;
}
static struct node *static_assert_decl (void)
{
  struct node *n = nd ("_Static_assert");
  next ();
  expect (P_LPAR);
  nd_add (n, cond ());
  if (isp (0, P_COMMA)) { next (); nd_add (n, string_lit ()); }
  expect (P_RPAR);
  expect (P_SEMI);
  return n;
}
static struct node *asm_label (void)
{
  struct node *a = nd ("asm");
  next ();
  expect (P_LPAR);
  nd_add (a, string_lit ());
  expect (P_RPAR);
  return a;
}
/* a declaration or a function definition, its specifiers read; where: 0
   file, 1 block, 2 struct */
static struct node *cxx_defdel (void);
/* 1 if the specifiers specs hold C++'s auto */
static int specs_auto (struct node *specs)
{
  long i = 0;
  while (i < specs->count) { if (nd_is (specs->kids[i], "auto")) return 1; i++; }
  return 0;
}
/* auto x{v}: the one value in the braces (C++17: of two, g++ stops) */
static struct node *auto_brace (void)
{
  struct node *e;
  expect (P_LBRACE);
  if (isp (0, P_RBRACE) || isp (0, P_LBRACE)) perr ("direct-list-initialization of auto requires exactly one element (g++)");
  e = assign ();
  if (isp (0, P_COMMA)) perr ("direct-list-initialization of auto requires exactly one element (g++)");
  expect (P_RBRACE);
  return e;
}
static struct node *decl_rest (struct node *specs, int flags, int where)
{
  struct node *d = nd1 ("decl", specs);
  int first = 1;
  if (isp (0, P_SEMI)) { next (); return d; }
  for (;;) {
    struct dinfo dinf;
    struct node *id = nd ("init decl");
    dinf.name = 0; dinf.params = 0; dinf.nparams = 0; dinf.func = 0;
    if (where == 2 && isp (0, P_COLON)) nd_add (id, nd ("?"));
    else nd_add (id, declarator (&dinf, 0));
    if (cxx_vspec) {
      if (cxx_vspec & 1) nd_add (specs, nd ("override"));
      if (cxx_vspec & 2) nd_add (specs, nd ("final"));
      cxx_vspec = 0;
    }
    if (where == 2 && isp (0, P_COLON)) { next (); nd_add (id, nd1 (":", cond ())); }
    if (kw (0) == K_ASM) nd_add (id, asm_label ());
    attributes (id);
    if (dinf.name && where != 2) bind_sym (dinf.name, (flags & F_TYPEDEF) ? 1 : 0);
    /* (C++, Q16: a typedef in a class, a member type: a type's name in the class's scope) */
    else if (dinf.name && c_cxx && (flags & F_TYPEDEF)) bind_sym (dinf.name, 1);
    if (first && (where != 2 || c_cxx) && dinf.func && (isp (0, P_LBRACE) || (where != 2 && starts_decl (0) && !(flags & F_TYPEDEF)))) {
      /* a function definition: its K&R declarations, its body in the scope
         of its parameters */
      struct node *f = nd1 ("fun def", specs);
      long mark = scope_in (), i = 0;
      long k = 0;
      while (k < id->count) { nd_add (f, id->kids[k]); k++; }
      while (i < dinf.nparams) { bind_sym (dinf.params[i], 0); i++; }
      while (!isp (0, P_LBRACE)) {
        int fl = 0;
        struct node *s = decl_specs (&fl);
        nd_add (f, decl_rest (s, fl, 1));
      }
      nd_add (f, block ());
      mark_off (f, tk (0 - 1)->p);
      scope_out (mark);
      return f;
    }
    /* (C++, M2 Q20 (a): = 0 after a method's declarator in its class, a pure virtual function: the node = 0) */
    if (c_cxx && where == 2 && dinf.func && isp (0, P_ASSIGN) && tk (1)->kind == T_NUM && tk (1)->len == 1 && tk (1)->p[0] == '0') {
      next ();
      next ();
      nd_add (id, nd ("= 0"));
    }
    else if (c_cxx && dinf.func && isp (0, P_ASSIGN) && (kw (1) == K_DEFAULT || (kw (1) == K_CXX && iskw (1, "delete")))) nd_add (id, cxx_defdel ());
    else if (isp (0, P_ASSIGN) && (where != 2 || c_cxx)) { next (); nd_add (id, nd1 ("=", initializer ())); }
    /* C++: T x (args); a constructor's arguments (direct initialization): the node args */
    else if (c_cxx && isp (0, P_LPAR) && where != 2) nd_add (id, call_args ("args"));
    /* (C++17, Q17's follow-ups: auto x{5}, of one value, is auto x = 5, the same tree) */
    else if (c_cxx && isp (0, P_LBRACE) && !dinf.func && specs_auto (specs)) nd_add (id, nd1 ("=", auto_brace ()));
    else if (c_cxx && isp (0, P_LBRACE) && !dinf.func) nd_add (id, nd1 ("=", initializer ()));
    mark_off (id, tk (0 - 1)->p);
    nd_add (d, id);
    first = 0;
    if (!isp (0, P_COMMA)) break;
    next ();
  }
  expect (P_SEMI);
  return d;
}
/* ( a, b, ... ): a node kind holding the arguments */
static struct node *call_args (char *kind)
{
  struct node *c = nd (kind);
  expect (P_LPAR);
  if (!isp (0, P_RPAR)) { nd_add (c, assign ()); while (isp (0, P_COMMA)) { next (); nd_add (c, assign ()); } }
  expect (P_RPAR);
  return c;
}
/* C++ (Q8): = default or = delete after a function's declarator: the node = default or = delete */
static struct node *cxx_defdel (void)
{
  expect (P_ASSIGN);
  if (kw (0) == K_DEFAULT) { next (); return nd ("= default"); }
  if (kw (0) == K_CXX && iskw (0, "delete")) { next (); return nd ("= delete"); }
  perr ("expected default or delete after a function's =");
  return 0;
}
/* C++: a constructor or a destructor, in its class (the name F) or outside it (F::F, F::~F): the node
   ctor or dtor holding its name (a leaf, or :: with the class and the name), its () (the parameters),
   for a constructor its inits (each init: a field's name and its args), and its block or ; */
static struct node *cxx_structor (struct node *name, int dtor)
{
  struct node *n = nd (dtor ? "dtor" : cxx_expl && cxx_cexp ? "ctor explicit constexpr" : cxx_expl ? "ctor explicit" : cxx_cexp ? "ctor constexpr" : "ctor"), *f = nd ("()"), *in = nd ("inits");
  long mark = scope_in ();
  nd_add (n, name);
  expect (P_LPAR);
  params (f, 0);
  expect (P_RPAR);
  exception_spec ();
  nd_add (n, f);
  /* (C++, M2 Q20 (a): a destructor's marks after its (): virtual (virtual ~F ()), override, final, = 0 (a pure one)) */
  if (dtor) {
    if (cxx_vdtor) nd_add (n, nd ("virtual"));
    cxx_vdtor = 0;
    while (tk (0)->kind == T_ID && kw (0) == K_NONE && (same (tk (0)->p, tk (0)->len, "override") || same (tk (0)->p, tk (0)->len, "final"))) {
      nd_add (n, nd (same (tk (0)->p, tk (0)->len, "override") ? "override" : "final"));
      next ();
    }
    if (isp (0, P_ASSIGN) && tk (1)->kind == T_NUM && tk (1)->len == 1 && tk (1)->p[0] == '0') {
      if (!cxx_class) perr ("= 0 on a destructor outside its class");
      next ();
      next ();
      nd_add (n, nd ("= 0"));
    }
  }
  if (!dtor && isp (0, P_COLON)) {
    next ();
    for (;;) {
      struct node *i = nd ("init");
      if (tk (0)->kind != T_ID) perr ("expected a field's name in a constructor's list");
      nd_add (i, take ());
      if (isp (0, P_LBRACE)) { nd_add (i, nd1 ("=", initializer ())); }
      else nd_add (i, call_args ("args"));
      nd_add (in, i);
      if (!isp (0, P_COMMA)) break;
      next ();
    }
  }
  if (!dtor) nd_add (n, in);
  if (isp (0, P_ASSIGN)) { nd_add (n, cxx_defdel ()); expect (P_SEMI); }
  else if (isp (0, P_SEMI)) nd_add (n, take ()); else nd_add (n, block ());
  scope_out (mark);
  return n;
}
/* C++: a conversion operator's declaration or definition from where its declarator starts (operator, or S::operator
   outside its class): its type's specifiers are its specifiers (explicit first, Q7's 3a), then decl_rest */
static struct node *conv_decl (int expl, int where)
{
  struct node *s = nd ("specs");
  long back = S->at;
  int f = 0;
  mark_off (s, tk (0)->p);
  if (expl) nd_add (s, nd ("explicit"));
  while (!is_opname (0)) next ();
  conv_type (s, &f);
  S->at = back;
  return decl_rest (s, f, where);
}
static struct node *member_c (void);
static struct node *using_decl (void);
static struct node *member (void)
{
  int expl = 0, cexp = 0;
  /* (C++, Q17's follow-ups: constexpr before a constructor, with explicit or not: the node ctor constexpr, ctor explicit
     constexpr) */
  if (c_cxx && cxx_class) {
    long j = 0;
    while (j < 2 && (iskw (j, "explicit") || iskw (j, "constexpr"))) j++;
    if (j && tk (j)->kind == T_ID && isp (j + 1, P_LPAR) && tk (j)->sym == cxx_class->sym && (iskw (0, "constexpr") || iskw (1, "constexpr"))) {
      while (j > 0) { if (iskw (0, "explicit")) expl = 1; else cexp = 1; next (); j--; }
    }
  }
  /* (C++: explicit before a constructor or a conversion operator, kept: the node ctor explicit, the specifier explicit) */
  if (c_cxx && cxx_class && iskw (0, "explicit") && kw (0) == K_CXX) {
    expl = 1;
    next ();
    if (!(tk (0)->kind == T_ID && isp (1, P_LPAR) && tk (0)->sym == cxx_class->sym) && !is_convname (0)) perr ("not yet: explicit before what is no constructor or conversion operator");
  }
  /* (C++, M2 Q19, Q20: virtual before a destructor: its mark virtual (cxx_structor); before a constructor, a conversion
     operator: not yet) */
  if (c_cxx && cxx_class && iskw (0, "virtual") && kw (0) == K_CXX) {
    if (isp (1, P_TILDE) && tk (2)->kind == T_ID && tk (2)->sym == cxx_class->sym) {
      next ();
      next ();
      cxx_vdtor = 1;
      return cxx_structor (nd1 ("~", take ()), 1);
    }
    if (is_convname (1) || (tk (1)->kind == T_ID && isp (2, P_LPAR) && tk (1)->sym == cxx_class->sym)) perr ("not yet: virtual before a constructor or a conversion operator");
    return member_c ();
  }
  if (c_cxx && cxx_class && is_convname (0)) return conv_decl (expl, 2);
  if (c_cxx && cxx_class && tk (0)->kind == T_ID && isp (1, P_LPAR) && tk (0)->sym == cxx_class->sym) {
    struct node *nm = take (), *r;
    cxx_expl = expl;
    cxx_cexp = cexp;
    r = cxx_structor (nm, 0);
    cxx_expl = 0;
    cxx_cexp = 0;
    return r;
  }
  if (c_cxx && cxx_class && isp (0, P_TILDE) && tk (1)->kind == T_ID && tk (1)->sym == cxx_class->sym) {
    struct node *nm;
    next ();
    nm = take ();
    return cxx_structor (nd1 ("~", nm), 1);
  }
  /* (C++, Q15: an access label, the leaf public:, private: or protected: among the members; a friend declaration, the
     node friend holding it: friend class Audit;, friend int peek (const Counter &c) { ... }) */
  if (c_cxx && kw (0) == K_CXX && (iskw (0, "public") || iskw (0, "private") || iskw (0, "protected")) && isp (1, P_COLON)) {
    struct node *a = nd (iskw (0, "public") ? "public:" : iskw (0, "private") ? "private:" : "protected:");
    mark_off (a, tk (0)->p);
    next ();
    next ();
    return a;
  }
  if (c_cxx && kw (0) == K_CXX && iskw (0, "friend")) {
    struct node *f = nd ("friend");
    mark_off (f, tk (0)->p);
    next ();
    if (kw (0) == K_CXX && !iskw (0, "class") && !iskw (0, "operator")) perr ("not yet: this C++ after friend");
    cxx_friend = 1;
    nd_add (f, member_c ());
    cxx_friend = 0;
    return f;
  }
  /* (C++, Q16: using X = T; a member type, the node using = holding its name and its type; a typedef's name) */
  if (c_cxx && kw (0) == K_CXX && iskw (0, "using") && tk (1)->kind == T_ID && kw (1) == K_NONE && isp (2, P_ASSIGN)) {
    struct node *u = nd ("using =");
    struct sym *y;
    mark_off (u, tk (0)->p);
    next ();
    y = tk (0)->sym;
    nd_add (u, take ());
    next ();
    nd_add (u, type_name ());
    expect (P_SEMI);
    bind_sym (y, 1);
    return u;
  }
  /* (C++, M2 Q24 (a): using Counter::add; in a class, the node using holding its qualified name, as Q9's) */
  if (c_cxx && kw (0) == K_CXX && iskw (0, "using") && !(kw (1) == K_CXX && iskw (1, "namespace"))) return using_decl ();
  if (c_cxx && kw (0) == K_CXX && !iskw (0, "class")) perr ("not yet in a class: this C++ (using namespace, a nested template)");
  return member_c ();
}
static struct node *member_c (void)
{
  int f = 0;
  struct node *s;
  if (tk (0)->kind == T_DIR) return nd1 ("directive", take ());
  if (kw (0) == K_STATICASSERT) return static_assert_decl ();
  if (isp (0, P_SEMI)) return take ();
  if (kw (0) == K_EXT) { next (); return nd1 ("__extension__", member ()); }
  s = decl_specs (&f);
  return decl_rest (s, f, 2);
}
static struct node *struct_body (void)
{
  struct node *b = nd ("{");
  next ();
  while (!isp (0, P_RBRACE)) {
    if (tk (0)->kind == T_EOF) perr ("a struct without its end");
    nd_add (b, member ());
  }
  next ();
  return b;
}

/* ---- statements ---- */
static struct node *statement (void);
static struct node *block_item (void);
static struct node *using_decl (void);
static struct node *asm_operands (void)
{
  struct node *c = nd (":");
  next ();
  while (!isp (0, P_COLON) && !isp (0, P_RPAR)) {
    struct node *o = nd ("operand");
    if (isp (0, P_LBRACK)) { next (); nd_add (o, nd1 ("[]", take ())); expect (P_RBRACK); }
    nd_add (o, string_lit ());
    expect (P_LPAR);
    nd_add (o, expr ());
    expect (P_RPAR);
    nd_add (c, o);
    if (!isp (0, P_COMMA)) break;
    next ();
  }
  return c;
}
static struct node *asm_stmt (void)
{
  struct node *a = nd ("asm");
  int sec = 0;
  next ();
  while (kw (0) == K_QUAL || kw (0) == K_FUNC || kw (0) == K_GOTO) nd_add (a, take ());
  expect (P_LPAR);
  nd_add (a, string_lit ());
  while (isp (0, P_COLON) && sec < 4) {
    if (sec < 2) nd_add (a, asm_operands ());
    else {
      struct node *c = nd (":");
      next ();
      while (!isp (0, P_COLON) && !isp (0, P_RPAR)) {
        if (sec == 2) nd_add (c, string_lit ()); else nd_add (c, take ());
        if (!isp (0, P_COMMA)) break;
        next ();
      }
      nd_add (a, c);
    }
    sec++;
  }
  expect (P_RPAR);
  return a;
}
static struct node *paren_expr (void) { struct node *e; expect (P_LPAR); e = expr (); expect (P_RPAR); return e; }
/* C++: a declaration as an if's, a switch's or a while's condition, T x = e: its
   value is x's. In C's tree: { T x = e; if (x) ... else ... } and the switch's so; a
   while's for (;;) { T x = e; if (!x) break; body }, x made again each round (a
   continue goes there too) */
static struct node *cxx_cond_stmt (int k)
{
  int f = 0;
  struct dinfo d;
  struct node *s, *dcl, *id, *nm, *b, *n;
  unsigned char *at;
  long mark = scope_in ();
  next ();
  expect (P_LPAR);
  at = tk (0)->p;
  s = decl_specs (&f);
  mark_off (s, at);
  dcl = nd1 ("decl", s);
  id = nd ("init decl");
  d.name = 0; d.params = 0; d.nparams = 0; d.func = 0;
  nd_add (id, declarator (&d, 0));
  attributes (id);
  if (!d.name) perr ("a condition's declaration without its name");
  bind_sym (d.name, 0);
  if (isp (0, P_ASSIGN)) next (); else if (!isp (0, P_LBRACE)) perr ("a condition's declaration without its value");
  nd_add (id, nd1 ("=", initializer ()));
  mark_off (id, tk (0 - 1)->p);
  nd_add (dcl, id);
  mark_off (dcl, at);
  expect (P_RPAR);
  nm = nd_text (d.name->p, d.name->len);
  b = nd1 ("block", dcl);
  if (k == K_WHILE) {
    struct node *body = nd ("block"), *brk = nd ("if");
    n = nd ("for");
    nd_add (n, nd (";")); nd_add (n, nd (";")); nd_add (n, nd (";"));
    nd_add (brk, nd1 ("!", nm));
    nd_add (brk, nd ("break"));
    nd_add (body, dcl);
    nd_add (body, brk);
    nd_add (body, statement ());
    nd_add (n, body);
    scope_out (mark);
    return n;
  }
  n = nd (k == K_IF ? "if" : "switch");
  nd_add (n, nm);
  nd_add (n, statement ());
  if (k == K_IF && kw (0) == K_ELSE) { next (); nd_add (n, statement ()); }
  nd_add (b, n);
  scope_out (mark);
  return b;
}
static struct node *statement1 (void)
{
  struct tok *t = tk (0);
  int k = kw (0);
  struct node *n;
  if (isp (0, P_LBRACE)) return block ();
  if (isp (0, P_SEMI)) return take ();
  if (t->kind == T_ID && k == K_NONE && isp (1, P_COLON)) {
    n = nd1 ("label", take ());
    next ();
    attributes (n);
    if (isp (0, P_RBRACE)) nd_add (n, nd (";")); else nd_add (n, block_item ());
    return n;
  }
  switch (k) {
  case K_CASE: {
    n = nd ("case");
    next ();
    nd_add (n, cond ());
    if (isp (0, P_ELL)) { next (); nd_add (n, cond ()); }
    expect (P_COLON);
    if (isp (0, P_RBRACE)) nd_add (n, nd (";")); else nd_add (n, block_item ());
    return n;
  }
  case K_DEFAULT:
    next ();
    expect (P_COLON);
    if (isp (0, P_RBRACE)) return nd1 ("default", nd (";"));
    return nd1 ("default", block_item ());
  case K_IF:
    /* C++17's if constexpr (c): the node if constexpr (Q17: csema keeps only the branch c takes) */
    if (c_cxx && iskw (1, "constexpr")) {
      n = nd ("if constexpr");
      next ();
      next ();
      if (isp (0, P_LPAR) && starts_decl (1)) perr ("not yet: a declaration in an if constexpr's condition");
      nd_add (n, paren_expr ());
      nd_add (n, statement ());
      if (kw (0) == K_ELSE) { next (); nd_add (n, statement ()); }
      return n;
    }
    if (c_cxx && isp (1, P_LPAR) && starts_decl (2)) return cxx_cond_stmt (K_IF);
    n = nd ("if");
    next ();
    nd_add (n, paren_expr ());
    nd_add (n, statement ());
    if (kw (0) == K_ELSE) { next (); nd_add (n, statement ()); }
    return n;
  case K_SWITCH:
    if (c_cxx && isp (1, P_LPAR) && starts_decl (2)) return cxx_cond_stmt (K_SWITCH);
    n = nd ("switch"); next (); nd_add (n, paren_expr ()); nd_add (n, statement ()); return n;
  case K_WHILE:
    if (c_cxx && isp (1, P_LPAR) && starts_decl (2)) return cxx_cond_stmt (K_WHILE);
    n = nd ("while"); next (); nd_add (n, paren_expr ()); nd_add (n, statement ()); return n;
  case K_DO:
    n = nd ("do");
    next ();
    nd_add (n, statement ());
    if (kw (0) != K_WHILE) perr ("expected while");
    next ();
    nd_add (n, paren_expr ());
    expect (P_SEMI);
    return n;
  case K_FOR: {
    long mark = scope_in ();
    n = nd ("for");
    next ();
    expect (P_LPAR);
    if (isp (0, P_SEMI)) nd_add (n, take ());
    else if ((starts_decl (0) && !cls_member_at (0)) || kw (0) == K_EXT) nd_add (n, block_item ());
    else { nd_add (n, nd1 ("expr", expr ())); expect (P_SEMI); }
    if (isp (0, P_SEMI)) nd_add (n, take ()); else { nd_add (n, nd1 ("expr", expr ())); expect (P_SEMI); }
    if (isp (0, P_RPAR)) nd_add (n, nd (";")); else nd_add (n, nd1 ("expr", expr ()));
    expect (P_RPAR);
    nd_add (n, statement ());
    scope_out (mark);
    return n;
  }
  case K_GOTO:
    next ();
    if (isp (0, P_STAR)) { next (); n = nd1 ("goto *", expr ()); }
    else { if (tk (0)->kind != T_ID) perr ("expected a label"); n = nd1 ("goto", take ()); }
    expect (P_SEMI);
    return n;
  case K_CONTINUE: case K_BREAK: n = take (); expect (P_SEMI); return n;
  case K_RETURN:
    next ();
    if (isp (0, P_SEMI)) { next (); return nd ("return"); }
    n = nd1 ("return", expr ());
    expect (P_SEMI);
    return n;
  case K_ASM: n = asm_stmt (); expect (P_SEMI); return n;
  case K_ATTR: {
    n = nd (";");
    attributes (n);
    expect (P_SEMI);
    return n;
  }
  }
  n = nd1 ("expr", expr ());
  expect (P_SEMI);
  return n;
}
static struct node *statement (void) { unsigned char *at = tk (0)->p; struct node *n = statement1 (); mark_off (n, at); return n; }
static struct node *block_item1 (void)
{
  int k = kw (0);
  if (tk (0)->kind == T_DIR) return nd1 ("directive", take ());
  if (k == K_STATICASSERT) return static_assert_decl ();
  if (k == K_LABEL) {
    struct node *n = nd ("__label__");
    next ();
    for (;;) { if (tk (0)->kind != T_ID) perr ("expected a label"); nd_add (n, take ()); if (!isp (0, P_COMMA)) break; next (); }
    expect (P_SEMI);
    return n;
  }
  /* (C++, Q9: a using-declaration or -directive in a block) */
  if (c_cxx && k == K_CXX && iskw (0, "using")) return using_decl ();
  if (c_cxx && k == K_CXX && iskw (0, "namespace")) perr ("not yet: a namespace's alias in a block");
  if (k == K_EXT && starts_decl (1)) { next (); return nd1 ("__extension__", block_item ()); }
  if (k == K_EXT && kw (1) == K_EXT) { next (); return nd1 ("__extension__", block_item ()); }
  if (tk (0)->kind == T_ID && k == K_NONE && isp (1, P_COLON)) return statement ();
  if (at_attr (0)) {
    /* attributes, then a ; (an attribute statement) or a declaration */
    long save = S->at;
    struct node *a = nd ("q");
    attributes (a);
    if (isp (0, P_SEMI)) { next (); a->text = (unsigned char *) ";"; a->len = 1; return a; }
    S->at = save;
  }
  /* (C++: a type's name and () is a temporary, no declarator, an expression statement: del () (p), a call of a class's
     temporary, gdb's tui) */
  if (starts_decl (0) && !(is_typename (0) && isp (1, P_COLON)) && !cls_member_at (0) && !(c_cxx && is_typename (0) && isp (1, P_LPAR) && isp (2, P_RPAR))) {
    int f = 0;
    struct node *s = decl_specs (&f);
    return decl_rest (s, f, 1);
  }
  return statement ();
}
static struct node *block_item (void) { unsigned char *at = tk (0)->p; struct node *n = block_item1 (); mark_off (n, at); return n; }
static struct node *block (void)
{
  struct node *b = nd ("block");
  long mark = scope_in ();
  expect (P_LBRACE);
  while (!isp (0, P_RBRACE)) {
    if (tk (0)->kind == T_EOF) perr ("a block without its end");
    nd_add (b, block_item ());
  }
  next ();
  scope_out (mark);
  return b;
}

/* ---- the unit ---- */
/* C++'s extern "C" (and "C++"): a linkage specification. extern "L" { ... }: its
   declarations are the unit's own (c_parse skips the braces); extern "L" decl:
   decl with extern (none before a typedef or static). C's names, C++'s the same
   while C++ has no overloading here (M0) */
/* (C++, Q5: a declaration of C's linkage has the leaf extern "C" last among its specifiers, so that csema keeps
   its plain name; c_linkc is the linkage of the braces now open, 1 C's, c_link1 that of the next declaration) */
static int c_linkc, c_link1, c_links[64], c_nlinks;
static int linkage_spec (void)
{
  int isc;
  if (!(c_cxx && same (tk (0)->p, tk (0)->len, "extern") && tk (1)->kind == T_STR)) return 0;
  isc = same (tk (1)->p, tk (1)->len, "\"C\"");
  if (isp (2, P_LBRACE)) {
    if (c_nlinks == 64) perr ("extern \"C\" { nested more than 64 deep");
    c_links[c_nlinks++] = c_linkc;
    c_linkc = isc;
    S->at += 3;
    return 1;
  }
  c_link1 = isc ? 1 : 2;
  if (kw (2) == K_TYPEDEF || same (tk (2)->p, tk (2)->len, "static")) { S->at += 2; return 0; }
  S->toks[S->at + 1] = S->toks[S->at];
  S->at++;
  return 0;
}
static struct node *cxx_structor (struct node *name, int dtor);
static struct node *conv_decl (int expl, int where);
static struct node *ns_def (void);
static struct node *using_decl (void);
static struct node *external (void)
{
  int k = kw (0);
  if (c_cxx && tk (0)->kind == T_ID && isp (1, P_SCOPE)) {
    /* C++: F::F (...) and F::~F () outside the class (io::F::F, a class of a namespace, Q9: the node :: of each part) */
    long i = 0;
    while (tk (i)->kind == T_ID && kw (i) == K_NONE && isp (i + 1, P_SCOPE)) i += 2;
    /* (Q16: a constructor's or destructor's parameters and inits in its class's scope: its member types) */
    if (i >= 2 && S->nsc && S->level == S->nslevel && S->qmark < 0
        && ((tk (i)->kind == T_ID && tk (i)->sym == tk (i - 2)->sym && isp (i + 1, P_LPAR))
            || (isp (i, P_TILDE) && tk (i + 1)->kind == T_ID && tk (i + 1)->sym == tk (i - 2)->sym))) {
      struct cns *c = ns_find (tk (0)->sym);
      long j = 2;
      while (c && j < i) { c = ns_child (c, tk (j)->sym); j += 2; }
      if (c) S->qmark = cls_reopen (c);
    }
    if (i >= 2 && tk (i)->kind == T_ID && tk (i)->sym == tk (i - 2)->sym && isp (i + 1, P_LPAR)) {
      struct node *q = nd ("::");
      while (i > 0) { nd_add (q, take ()); next (); i -= 2; }
      nd_add (q, take ());
      return cxx_structor (q, 0);
    }
    if (i >= 2 && isp (i, P_TILDE) && tk (i + 1)->kind == T_ID && tk (i + 1)->sym == tk (i - 2)->sym) {
      struct node *q = nd ("::");
      while (i > 0) { nd_add (q, take ()); next (); i -= 2; }
      next ();
      nd_add (q, nd1 ("~", take ()));
      return cxx_structor (q, 1);
    }
    /* (S::operator bool () const { ... }: a conversion operator outside its class) */
    if (i >= 2 && is_convname (i)) return conv_decl (0, 0);
  }
  /* C++ (Q9): a namespace's definition or alias, a using-declaration or -directive */
  if (c_cxx && kw (0) == K_CXX && iskw (0, "namespace")) return ns_def ();
  if (c_cxx && kw (0) == K_FUNC && iskw (0, "inline") && kw (1) == K_CXX && iskw (1, "namespace")) return ns_def ();
  if (c_cxx && kw (0) == K_CXX && iskw (0, "using")) return using_decl ();
  if (tk (0)->kind == T_DIR) return nd1 ("directive", take ());
  if (isp (0, P_SEMI)) return take ();
  if (k == K_STATICASSERT) return static_assert_decl ();
  if (k == K_EXT) { next (); return nd1 ("__extension__", external ()); }
  if (k == K_ASM) { struct node *a = asm_stmt (); expect (P_SEMI); return a; }
  {
    int f = 0, lc = c_link1 ? c_link1 == 1 : c_linkc;
    unsigned char *at = tk (0)->p;
    struct node *s;
    c_link1 = 0;
    s = decl_specs (&f);
    mark_off (s, at);
    if (lc) nd_add (s, nd ("extern \"C\""));
    return decl_rest (s, f, 0);
  }
}
/* the declarations up to the end of the unit, or (inns) to the } of a namespace: into to; extern "C" { } and
   extern "C++" { } skipped (their declarations to's) */
static void externals (struct node *to, int inns)
{
  long open = 0;
  for (;;) {
    if (tk (0)->kind == T_EOF) { if (inns) perr ("a namespace without its }"); break; }
    if (linkage_spec ()) { open++; continue; }
    if (open && isp (0, P_RBRACE)) { next (); open--; c_linkc = c_links[--c_nlinks]; continue; }
    if (inns && isp (0, P_RBRACE)) { next (); return; }
    S->qmark = -1;
    nd_add (to, external ());
    if (S->qmark >= 0) { scope_out (S->qmark); S->qmark = -1; }
  }
  if (open) perr ("an extern \"C\" { without its }");
}
/* a namespace's name, [::] a :: b, as a leaf or the node ::, the namespace it names in c */
static struct node *ns_name (struct cns **c)
{
  long n = qual_len (0), i = 2;
  struct cns *x;
  if (!n) {
    if (tk (0)->kind != T_ID || kw (0) != K_NONE) perr ("expected a namespace's name");
    x = ns_find (tk (0)->sym);
    if (!x) perr ("not a namespace's name");
    *c = x;
    return take ();
  }
  if (isp (0, P_SCOPE)) { x = S->nsroot; i = 1; } else x = ns_find (tk (0)->sym);
  while (x && i < n) { x = ns_child (x, tk (i)->sym); i += 2; }
  if (!x) perr ("not a namespace's name");
  *c = x;
  return qual_node (n);
}
/* the namespace s in the one open now opened (made where new): its names and its using-directives' bound in a scope of
   its own; the undo mark of that scope */
static long ns_open (struct sym *nm, int inl)
{
  struct sym *q = ns_qsym (S->nsc, nm);
  struct cns *c = q->ns;
  long mark, i = 0;
  if (c && c->full != q) perr ("not yet: a namespace's alias opened as a namespace");
  if (!c) {
    c = alloc (sizeof (struct cns));
    c->full = q;
    c->up = S->nsc;
    c->inl = inl;
    q->ns = c;
  } else if (inl && !c->inl) perr ("an inline namespace that was not inline before");
  mark = scope_in ();
  S->nsc = c;
  S->nslevel = S->level;
  ns_bind_all (c, 0);
  while (i < c->ndirs) { ns_bind_all (c->dirs[i], 0); i++; }
  return mark;
}
/* C++ (Q9): namespace a { ... }, namespace a::b { ... } (the node namespace in the node namespace), inline namespace a
   { ... }, namespace { ... } (the node unnamed namespace: its names are the namespace's around it), namespace f = a::b;
   (the node namespace =): each node a namespace's name, then its declarations */
static struct node *ns_def (void)
{
  struct node *top = 0, *cur = 0, *k;
  struct sym *names[64];
  struct cns *outer = S->nsc, *opened[64];
  long marks[64], n0[64], np = 0, i;
  int inl = 0, lvl = S->nslevel;
  if (S->level != S->nslevel) perr ("a namespace's definition in a block");
  if (kw (0) == K_FUNC) { inl = 1; next (); }
  next ();
  if (!inl && tk (0)->kind == T_ID && kw (0) == K_NONE && isp (1, P_ASSIGN)) {
    struct sym *a = tk (0)->sym;
    struct cns *to;
    k = nd ("namespace =");
    nd_add (k, take ());
    next ();
    nd_add (k, ns_name (&to));
    expect (P_SEMI);
    ns_qsym (S->nsc, a)->ns = to;
    return k;
  }
  if (isp (0, P_LBRACE) || (at_attr (0) && !inl)) {
    struct node *a = nd ("q");
    attributes (a);
    expect (P_LBRACE);
    k = nd ("unnamed namespace");
    externals (k, 1);
    return k;
  }
  for (;;) {
    if (tk (0)->kind != T_ID || kw (0) != K_NONE) perr ("expected a namespace's name");
    if (np == 64) perr ("namespaces nested more than 64 deep in one definition");
    k = nd (inl ? "inline namespace" : "namespace");
    names[np++] = tk (0)->sym;
    nd_add (k, take ());
    if (cur) nd_add (cur, k); else top = k;
    cur = k;
    if (!isp (0, P_SCOPE)) break;
    if (inl) perr ("an inline namespace of a nested name");
    next ();
  }
  { struct node *a = nd ("q"); attributes (a); }
  expect (P_LBRACE);
  i = 0;
  while (i < np) {
    marks[i] = ns_open (names[i], inl);
    opened[i] = S->nsc;
    n0[i] = S->nsc->nents;
    i++;
  }
  externals (cur, 1);
  while (np > 0) {
    struct cns *c;
    np--;
    c = opened[np];
    scope_out (marks[np]);
    S->nsc = np ? opened[np - 1] : outer;
    S->nslevel = np ? lvl + np : lvl;
    /* (an inline namespace's names stay the namespace's around it) */
    if (c->inl) ns_bind_all (c, n0[np]);
  }
  return top;
}
/* C++ (Q9): using a::x; (the node using holding the name: x bound here as what a::x is, a type or not) and using
   namespace a::b; (the node using namespace: its names bound here, and again where this namespace is opened again) */
static struct node *using_decl (void)
{
  struct node *n;
  next ();
  if (kw (0) == K_CXX && iskw (0, "namespace")) {
    struct cns *c, *at = S->nsc;
    next ();
    n = nd1 ("using namespace", ns_name (&c));
    expect (P_SEMI);
    ns_bind_all (c, 0);
    if (S->level == S->nslevel && at != S->nsroot) {
      if (at->ndirs == at->roomdirs) {
        long m = at->roomdirs * 2 + 4, i = 0;
        struct cns **a = alloc (m * sizeof (struct cns *));
        while (i < at->ndirs) { a[i] = at->dirs[i]; i++; }
        at->dirs = a;
        at->roomdirs = m;
      }
      at->dirs[at->ndirs++] = c;
    }
    return n;
  }
  {
    long qn = qual_len (0);
    struct sym *q, *last;
    if (!qn) {
      if (tk (0)->kind == T_ID && isp (1, P_ASSIGN)) perr ("not yet: an alias declaration (using X = T)");
      perr ("expected a qualified name after using");
    }
    q = qual_sym (0, qn);
    last = tk (qn - 1)->sym;
    n = nd1 ("using", qual_node (qn));
    expect (P_SEMI);
    if (q && q->qty) { last->tag = q->qtag; bind_sym (last, q->qty); }
    else bind_sym (last, 0);
    return n;
  }
}
static void keywords (void)
{
  long i = 0;
  char *tn[] = { "__builtin_va_list", "__int128_t", "__uint128_t", 0 };
  while (kwords[i]) {
    struct sym *s = intern ((unsigned char *) kwords[i], cstrlen (kwords[i]));
    long c = 0;
    if (c_cxx) while (conlywords[c] && !same ((unsigned char *) kwords[i], cstrlen (kwords[i]), conlywords[c])) c++;
    s->kw = c_cxx && conlywords[c] ? K_NONE : kclass[i];
    i++;
  }
  i = 0;
  while (c_cxx && cxxwords[i]) { intern ((unsigned char *) cxxwords[i], cstrlen (cxxwords[i]))->kw = K_CXX; i++; }
  i = 0;
  while (tn[i]) { intern ((unsigned char *) tn[i], cstrlen (tn[i]))->istype = 1; i++; }
}
/* the tokens of a unit, one a line (cparse -t): kind, a tab, the token; an operator's
   own spelling after its word (C++'s and as &&); a keyword's class */
void c_tokens (unsigned char *src, long n, char *name)
{
  long i = 0;
  st_init ();
  S->name = name;
  S->src = src;
  keywords ();
  lex (src, n);
  while (i < S->ntok) {
    struct tok *t = &S->toks[i];
    char *k = t->kind == T_ID ? (t->sym->kw == K_CXX ? "c++ kw" : t->sym->kw != K_NONE ? "kw" : "id") : t->kind == T_NUM ? "num" : t->kind == T_CHR ? "chr"
      : t->kind == T_STR ? "str" : t->kind == T_P ? "p" : t->kind == T_DIR ? "dir" : "eof";
    out_num (t->ln); out_str (" "); out_str (k); out_str ("\t"); out_bytes (t->p, t->len);
    if (t->kind == T_P && !same (t->p, t->len, ptext[t->id])) { out_str (" "); out_str (ptext[t->id]); }
    out_str ("\n");
    i++;
  }
}
struct node *c_parse (unsigned char *src, long n, char *name)
{
  struct node *root = nd ("");
  st_init ();
  S->name = name;
  S->src = src;
  keywords ();
  lex (src, n);
  S->at = 0;
  c_linkc = 0; c_link1 = 0; c_nlinks = 0;
  if (c_cxx) { S->nsroot = alloc (sizeof (struct cns)); S->nsc = S->nsroot; S->nslevel = S->level; }
  externals (root, 0);
  return root;
}
#include "cpr.c"
/* the bytes of the tree under n, its hashes worked out (FF.pm's emit) */
void nd_emit (struct node *n)
{
  unsigned char b[1];
  long i = 0;
  out_bytes (n->hash, 32);
  b[0] = n->count;
  out_bytes (b, 1);
  while (i < n->count) { nd_emit (n->kids[i]); i++; }
  b[0] = n->len;
  out_bytes (b, 1);
  out_bytes (n->text, n->len);
}
