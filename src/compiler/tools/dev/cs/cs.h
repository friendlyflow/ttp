/* Copyright (C) 2026 Nico Verrijdt
   This file is part of ttp. It is free software: you can redistribute it
   and/or modify it under the terms of the GNU General Public License as
   published by the Free Software Foundation, version 3 of the License.
   It comes with no warranty. See the file LICENSE for the full text.  */

/* cs.h: the types and semantics of C (dev source of tools/csem.ff) */
struct cs_buf { unsigned char *p; long n; long room; };
struct cs_ty {
  int k;                /* TY_ */
  int q;                /* Q_ */
  struct cs_ty *to;        /* pointee, element, return, a typedef's type, complex/vector/isatomic element */
  long long n;          /* array count (-1 none, -2 variable), vector bytes, _BitInt nbits */
  struct cs_rec *rec;      /* struct, union, enum */
  struct cs_ty **ps;       /* a function's parameters (as declared, adjusted) */
  long np;
  int var, proto, noret;
  unsigned char *name;  /* a typedef's name */
  long nlen;
  long long algn;      /* a typedef's aligned (bytes), 0 none */
  int pq;               /* an array parameter's qualifiers (in its []), its pointer's */
  struct node *count;   /* a variable-length array's count as cparse has it */
  struct cs_ex *countx; /* and as an expression, where its names are looked up */
  int pcs;              /* a function type's pcs ("aapcs") */
  int ref;              /* C++: a TY_PTR that is a reference, 1 T &, 2 T && (question 4: an address underneath) */
  int isauto;           /* C++ (Q17): auto's place, a type not yet found (an int underneath): a variable's or a function's */
};
struct cs_field {
  unsigned char *name; long nlen;
  struct cs_ty *t;
  long long width;      /* a bitfield's, -1 none */
  long long off;        /* nbits */
  long long algn;      /* aligned (bytes), 0 none */
  int packed;
  struct cs_field *nxt;
  long long alnmax; int hasaln;   /* its aligned attribute's largest */
  int anon;             /* C11's anonymous member */
  struct node *dmi;     /* C++: its default member initializer (the = or { } of the class) */
  int acc;              /* C++ (Q15): its access: 0 public, 1 protected, 2 private */
  int isbase;           /* C++ (M2 Q18): its class's base subobject (no name, first): struct / base / Shape */
  int bwhole;           /* C++ (M2 Q18, Q21): a base subobject that is POD for layout, its tail padding kept (base / whole / A1) */
};
/* C++ (Q15): a class's friend: k 1 a function (its full name and type; d its declaration, def its definition in the class),
   2 a class (r), 3 a method of a class r (its own name and type) */
struct cs_friend { int k; unsigned char *name; long nlen; struct cs_ty *t; struct cs_rec *r; struct cs_decl *d; struct node *def; struct cs_friend *nxt; };
/* a record's members and the records and enums defined in it, in their order (T3c) */
struct cs_inner { struct cs_rec *r; struct cs_field *f; struct cs_inner *nxt; };
/* C++ (M2 Q24 (a)): a using-declaration in a class (using Counter::add;): the name it brings from the base from, with the
   access of where it stands */
struct cx_using { unsigned char *name; long nlen; struct cs_rec *from, *in; int acc; struct node *where; struct cx_using *nxt; };
struct cs_rec {
  int k;                /* TY_STRUCT, TY_UNION, TY_ENUM */
  unsigned char *tag; long tlen;
  unsigned char *loc; long llen;   /* an anonymous one's place: (anon at FILE:L:C) */
  unsigned char *td; long tdlen;   /* the typedef that names an anonymous one */
  struct cs_field *first, *last;
  int complete, packed, transparent, laid;
  long long algn;      /* aligned (bytes), 0 none */
  long long bytes, isal;   /* bytes */
  struct cs_ty *intty, *promo;        /* an enum's integer type and its promotion */
  struct cs_inner *in_first, *in_last;
  struct cs_decl **enums; long nenums;   /* an enum's constants */
  long long alnmax; int hasaln; long long tdalign;   /* its aligned attribute's largest; the aligned of the typedef that defines it */
  struct cs_rec *allnext;  /* all the unit's records and enums, in the order of their definitions */
  unsigned char *dtext; long dlen;   /* its definition's text */
  struct cs_decl *infn;    /* the function it is defined in */
  long nfn;
  /* C++ (lane A-cxx): its methods, constructors and destructor, in their order */
  struct cs_decl **meth; long nmeth, roommeth;
  /* C++ (the master's ruling of 2026-12-14): it declares a move constructor or move assignment, so C++ deletes the copy
     constructor (1) and the copy assignment (2) it does not declare, a trivial = default one too (cx_class_done) */
  int delcopy;
  int mdone;               /* its methods' bodies read (cx_class_done): a member C++ makes later gets its body at once */
  struct cs_nsp *nsp;      /* C++ (Q9): the namespace it is declared in (its methods' names are looked up there) */
  int unnamed;             /* C++: defined in an unnamed namespace, the unit's own (no other unit's one class: no one-definition rule) */
  long ownid;              /* C++: a class of a function or of an unnamed namespace (its unit's own): a number of its own, in its methods' keys (cx_vkey): two units' classes of one name are two classes, each with its methods */
  struct cs_decl *ops[4];  /* C++ (Q10): its own operator new, delete, new[], delete[] (functions of the page, S::operator new) */
  /* C++ (Q13): its static data members, in their order (their declarations in the class) */
  struct cs_decl **sdat; long nsdat, roomsdat;
  /* (Q14, the user's 1b 2a 3a) an enum: scoped (enum class, its constants named Color::red), its underlying type as the
     source writes it (enum E : short, C23's too), 0 where none is written */
  int scoped; struct cs_ty *fixed;
  /* C++ (Q15, the user's (b) of 2026-12-18): written with class (its members private until a label), the access of the
     members its body declares now, 1 if a field is not public (no aggregate), its friends in their order; hfr: it has a
     friend function first declared in it, found only through an argument of this class (argument-dependent lookup) */
  int iscls, acc, nonpub, hfr; struct cs_friend *fr1, *frl;
  /* C++ (Q16, the user's "b 2" of 2026-12-18): a nested type's class (its full name its class's, ::, its own: List::Node),
     its access there; hasnest: the class has nested types, member types or enumerators (bound by their full names);
     inlisted: noted among its class's members (cs_inner) where its class declares it */
  struct cs_rec *outer; int racc, hasnest, inlisted;
  /* (cl) where it goes among its class's node's children (their count before it), and that node's count */
  long nestat, clkids;
  /* C++ (M2 Q18, the user's "b, L1" of 2026-12-20): its base class (struct Square : Shape), its field first (isbase);
     whole: the base is POD for layout, its tail padding kept (base / whole / A1); dsize: its data size in nbits (the end
     of its last field, without the padding after it: a derived class's fields may go there, Itanium's dsize) */
  struct cs_rec *base; int bwhole; long long dsize;
  /* C++ (M2 Q19, the user's (a) of 2026-12-20): dynamic (a vptr at 0: a virtual function of its own or a dynamic base),
     its vtable's slots (its base's first, an override in its base's slot, its new ones after) */
  int dyn; long nvirt;
  /* C++ (M2 Q24 (a)): its base's access (1 protected, 2 private: a class's base is private by default), as macc; its
     using-declarations */
  int bacc; struct cx_using *usings;
  /* C++ (M2 Q21, the user's (a) of 2026-12-20): its bases in their order (struct Square : Shape, Named): their classes,
     their fields (the first nbase of its fields), their access (as bacc); base, bwhole and bacc are the first's */
  struct cs_rec *bases[16]; struct cs_field *bfld[16]; int baccs[16]; int nbase;
  /* C++ (M2 Q22a (a), the user's of 2026-12-30): the index of its primary base among bases, the first dynamic one (0 where
     none is): base, bwhole and bacc are that one's, laid out at 0 (Itanium's primary base) */
  int pk;
  /* C++ (Q22, batch 3): bvirt: its base k virtual (base / virtual / B); vb: each virtual base of its whole graph once, in
     Itanium's inheritance graph order, and vboff its offset in nbits in an object of the class itself (cs_layout);
     nvsize, nvalign: its non-virtual part's data size and alignment in nbits, what it takes as a base (its dsize and
     alignment where it has no virtual base) */
  int bvirt[16]; struct cs_rec *vb[32]; long long vboff[32]; int nvb; long long nvsize, nvalign;
  int final;            /* C++ (M2 Q20): declared final (struct Leaf final : Mid): no class derives from it */
  /* C++ (Q23): ttpc makes its type_info where the program has dynamic cast or typeid: a dynamic class, a base of one, a class
     typeid (T) or dynamic_cast names (cx_ti_want); its node then has typeinfo name / its Itanium name (cl_ti_name) */
  int tiwant;
  /* C++ (M3 step 3): a class template's instance (Box<int>): its template, its arguments (ntargs, the defaults too),
     the template's instance before it (cx_t.c) */
  struct cx_tmpl *tmpl; struct cx_targ *targs; int ntargs, isinst; struct cs_rec *instnext;
  unsigned char *lname; long lnlen;   /* (the user's 5 (a)) an instance's full name, where its name is cut (over 200 bytes) */
};
struct cs_decl {
  int k;                /* DK_ */
  unsigned char *name; long nlen;
  struct cs_ty *t;
  long long val;        /* an enumerator's */
  int sc;               /* SC_ */
  int builtin;          /* a builtin of the prelude */
  int hasbody, kr, inl;
  long long algn;
  struct cs_decl *prev;
  /* for the C layer (T3c) */
  struct cs_spec *sp;      /* its attributes */
  struct cs_ex *init;
  struct cs_st *body;
  struct cs_pdecl *ps; long np;
  long off;             /* its name's place */
  int local, tls, errfn, hasinit, uns;
  char *global;         /* a function's static: its name as a global */
  struct cs_decl *fnnext;
  struct cs_rec **tags; long ntags, roomtags;   /* the records and enums its body defines */
  struct cl_unit *unit;    /* the unit it is reached from */
  unsigned char *dtext; long dlen;   /* its definition's text, as clang's range (c2ff's def_text): from its specifiers to its last token */
  /* C++ (lane A-cxx): a method's class, kind (1 a method, 2 a constructor, 3 the destructor), const,
     its definition's node, its this; its key among the C layer's functions (S::get); its tree node, written */
  struct cs_rec *cls; int mkind, mconst; struct node *mdef; struct cs_decl *thisd; char *mkey; void *mnode;
  /* C++: a variable of a class with a constructor: the constructor it runs and its arguments (F f (3), G g) */
  struct cs_decl *ctor; struct cs_ex **cargs; long ncargs;
  /* C++: a local of a class with a constructor or destructor whose calls cx_locals wrote (Q5's 1B): 1; 2 cx_locals' own
     local of a return's value (returned, never renamed) */
  int cxdone;
  /* C++: a function of C's linkage (extern "C", an asm label, main, a builtin): its plain name, no overloads' (Q5) */
  int clink;
  /* C++: explicit (a constructor's or a conversion operator's), a conversion operator (its name operator, byte 3 and its
     result's signature: cl names it by its type, Q7) */
  int mexpl, conv;
  /* C++: = delete (Q8: a call of it stops csema, as g++) */
  int mdel;
  /* C++: a constructor or destructor C++ makes that csema does not make yet (an array field of a class with one): a call
     of it stops, not yet; mdel is set too, so that it is never written */
  int mnoty;
  /* C++ (Q8's 2a, 3): a member C++ makes (1, the mark implicit) or one = default (2, the mark default), its body made */
  int mimpl;
  /* C++ (the user's answer of 2026-12-14 to 2(b)): a member = default, read when its class is complete: its kind as
     cx_impl_node's, where it is declared */
  int mdk; struct node *mdwhere;
  /* C++ (Q10): the C++ runtime's operator new, delete, new[] or delete[] of the prelude (csema_main.c): a program's own
     definition of that function replaces it (cl_t.c) */
  int rtop;
  /* C++ (Q9): a using-declaration's own declaration of a function in a set of overloads it joins: the function it is */
  struct cs_decl *ualias;
  /* C++ (Q12): its parameters' default arguments (np of them, 0 where none), read where each declaration gives them and
     shared by its redeclarations; a call that leaves arguments out gets copies of them (cx_dflt_fill) */
  struct cs_ex **dfl;
  /* C++ (Q13): a static member (1): a method without this, or a variable of the page named by its class (Pool::count,
     its own name after the class's and ::); a static variable's place among its class's fields (how many come before) */
  int mstatic; long mfpos;
  /* C++ (Q15): a member's access (0 public, 1 protected, 2 private) */
  int macc;
  /* C++ (Q17, the user's "1b 2a 3b 4a"): written with auto (a local's type, a function's result: the tree has the word
     auto there, ttpc finds the type from the value); constexpr (the mark constexpr first under its name) */
  int cxauto, cexpr;
  /* C++ (Q17's follow-ups, the user's (a) of 2026-12-20): a variable's auto under *, & or && (cxaw: their words from auto
     out, 1 * pointer, 2 & reference, 3 && moved, cxak of them); a constexpr object its constructor built while csema
     compiled (cfields: the mark fields before its items, no constructor's call) */
  int cxak, cfields;
  unsigned char cxaw[8];
  /* C++ (M2 Q19): virtual (declared so, or an override); its slot in its class's vtable; the function it overrides at the
     root (its name is that one's: the variant name of overloads); final */
  int mvirt, mfinal; long vslot; struct cs_decl *mover;
  /* C++ (M2 Q20 (a)): pure (= 0: the mark pure after virtual; its body kept where it has one) */
  int mpure;
  int hdrq;             /* a local header, its list's first child: header' (header: there is the log of auto free) */
  int tparm;            /* C++ (M3 step 3): an instance's parameter, a member type or a constant (cx_bind_params) */
  struct node *mtparams;   /* C++ (M3 step 3): a method of an instance defined outside its class template: that
                              definition's own parameters, bound to the instance's arguments where its body is made */
};
struct cs_ex {
  int k;                /* E_ */
  int op;               /* an operator's, a cast's kind */
  struct cs_ty *t;
  int lv;               /* an lvalue */
  struct cs_ex **kid; long nk, room;
  unsigned char *name; long nlen;
  long long val; int isval; int isnull;
  struct cs_ty *lhsty, *resty;   /* CASS's computation types; sizeof's argument type */
  struct cs_decl *d;
  struct cs_field *fd;     /* a member's field */
  int arrow;
  unsigned char *text; long tlen;  /* a statement expression's lines */
  struct node *src;
  int paren;            /* the parentheses around it */
  struct cs_st *st;     /* a statement expression's block */
  long lk;              /* && of a label: as cs_st's */
  int bare;             /* C++: a member named alone in a method (n for this->n) */
  struct cs_ty **tys;   /* _Generic: each association's type, 0 for its default; val the one selected, its kids x and then their values */
  int ovl;              /* C++: a function's name that has overloads, not yet called (cs_call picks one) */
  int xv;               /* C++: an object cast to its class's && ((T &&) x): no lvalue, but bound as one (Q8) */
  int ncast;            /* C++ (Q11): a cast by name made it: 1 static_cast, 2 const_cast, 3 reinterpret_cast (its word in the
                           tree: static cast, const cast, reinterpret cast, where C's cast stands or before the value) */
  struct cs_ty *ncty;   /* C++ (Q11): that cast's type, as written (T &&) */
  struct cs_rec *qcls;  /* C++ (M2 Q18): a member named by its class (Shape::area, q.Shape::area): that class (cl: Shape::area) */
  struct cx_using *usg; /* C++ (M2 Q24): a method named on an object of a class whose using-declaration brings that name */
  int upcast;           /* C++ (M2 Q18): a conversion of a derived class's address to its base's: no cast in the tree */
};
/* a statement (T3c) */
enum { S_BLOCK, S_EXPR, S_IF, S_WHILE, S_DO, S_FOR, S_SWITCH, S_CASE, S_DEFAULT, S_LABEL, S_GOTO, S_IGOTO, S_RETURN, S_ASM, S_BREAK, S_CONTINUE, S_NULL, S_DECL };
struct cs_dl { struct cs_decl *d; int kind; struct cs_ex *msg; struct cs_dl *nxt; };   /* kind 0 a declaration, 1 a _Static_assert, 2 a typedef */
struct cs_st {
  int k;
  long off;
  struct cs_ex *e, *e2, *e3;
  struct cs_st *a, *b;
  struct cs_st **kid; long nk, room;
  long lk;              /* a label's, a goto's: GNU's __label__, its number among the function's of that name, or 0 */
  unsigned char *name; long nlen;
  struct cs_dl *dl, *dlast;
  struct cs_ex **ops; long nops;   /* an asm statement's operands, the outputs first */
  struct node *src;
  int objret;           /* C++ (Q8's 4a): a return of an object of a class with copy members or a destructor: cx_locals builds
                           it in the result's place (the named return value) or writes its copy or move */
};
/* the unit's declarations, in their order (T3c) */
enum { TOP_VAR, TOP_FN, TOP_TYPEDEF, TOP_REC, TOP_ENUM, TOP_ASM, TOP_WEAK };
struct cs_top { int k; struct cs_decl *d; struct cs_rec *r; struct node *src; struct node *specs; struct cs_top *nxt; };
void cl_options (char *page, char *glibc_src, char *libgcc_src, char *shared, char **roots, long nroots);
void cl_new_unit (char *name, int object);
void cl_unit_path (char *path);
/* (C++, Q23c: 1 once a unit has a dynamic_cast or a typeid, the tree's words dynamic cast and typeid: the runtime's unit
   (csema -R) is read after the program's, its __dynamic_cast and the classes' vtables wanted (cl_rtti_roots)) */
extern int cs_rtti_used;
void cl_rtti_roots (void);
void cl_finish (void);
void cl_options2 (char *program, char *indexf, int start, char **zero, long nzero, char **weak, long nweak, int keep_going);
void cl_option_with (char *spec);
void cl_statics_file (char *f);
void cl_asm_names (char **v, long n);
void cl_statics_out (char *f);
void cl_tree (char *name, char *spdx, char *copying, char *build, int groups);
void cl_tree_more (char *src, char *build, char *name, char *spdx, char *copying);
void cs_run (struct node *root, unsigned char *src, long n, long skip, int target, int mode, char *name);
