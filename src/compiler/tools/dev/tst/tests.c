/* Copyright (C) 2026 Nico Verrijdt
   This file is part of ttp. It is free software: you can redistribute it
   and/or modify it under the terms of the GNU General Public License as
   published by the Free Software Foundation, version 3 of the License.
   It comes with no warranty. See the file LICENSE for the full text.  */

/* tests.c: dev source of tools/tests.ff, src/glibc/tests.pl in ff: glibc's
   own tests of an area, what glibc's build made of them, each one's run of
   gcc's build and of ttpc's against each other, and the table of all of
   them. The same output and status as the Perl, which stays as a
   cross-check (make tests-crosscheck):

     tests mk <obj dir> <area> <pattern>
     tests why <log>
     tests locales <area Makefile>
     tests run <dir> <test> <input> [NAME=VALUE...] <slot command> -- <qemu> <cpu>... [-- <arg>...]
     tests table <area> <target> <dir> <test>...

   as tests.pl's (its comment says each). Where the Perl runs ar t, this
   reads the archive itself; where it forks, goes to the run's folder and
   opens the test's input and outputs, this runs /bin/sh -c to do that and
   exec the slot command. On s2ff's lib.c, copied from tools/dev/s2ff. */

#include "lib.c"

long ts_run (char *path, char **argv, char **envp);
long ts_mkdir (char *path);

static char **envp_;
static void die_errno (char *what, struct str *f, long err)
{
  struct str *m = s_of ("tests: "); s_cat (m, what); s_app (m, f); s_cat (m, ": "); s_cat (m, strerror_of (err)); s_cat (m, "\n");
  die_status = (int) err;
  die_s (m);
}
static struct str *read_or_die (char *what, struct str *f)   /* the file's bytes, else Perl's die of its open */
{
  long fd = s2_open ((char *) f->p);
  struct str *t;
  if (fd < 0) die_errno (what, f, -fd);
  s2_close (fd);
  t = read_all ((char *) f->p);
  if (!t) die_errno (what, f, 5);
  return t;
}
static struct str *slurp (struct str *f) { struct str *t = read_all ((char *) f->p); return t ? t : s_of (""); }
static struct str *argv_s (char **argv, long i, long argc) { return i < argc ? s_of (argv[i]) : s_of (""); }
/* a vector of strings as C's argv (or envp) */
static char **cvec (struct vec *v)
{
  char **a = alloc ((v->n + 1) * sizeof (char *));
  long i;
  for (i = 0; i < v->n; i++) a[i] = (char *) ((struct str *) v->v[i])->p;
  a[v->n] = 0;
  return a;
}
/* a program by its name, as execvp finds it: the name with a slash as it is, else the first in PATH there */
static struct str *path_of (struct str *name)
{
  long i, e = 0;
  struct str *pathv = 0;
  for (i = 0; i < name->n; i++) if (name->p[i] == '/') return name;
  for (i = 0; envp_ && envp_[i]; i++) if (msame ((unsigned char *) envp_[i], (unsigned char *) "PATH=", 5)) { pathv = s_of (envp_[i] + 5); break; }
  if (!pathv) pathv = s_of ("/bin:/usr/bin");
  while (e <= pathv->n) {
    long b = e;
    struct str *c;
    while (e < pathv->n && pathv->p[e] != ':') e++;
    c = b == e ? s_of (".") : s_sub (pathv, b, e);
    s_chr (c, '/'); s_app (c, name);
    if (f_exists ((char *) c->p)) return c;
    e++;
  }
  return name;
}
/* system ('rm', '-rf', path) */
static void rm_rf (struct str *path)
{
  struct vec *a = v_new ();
  v_push (a, s_of ("rm")); v_push (a, s_of ("-rf")); v_push (a, path);
  ts_run ((char *) path_of (s_of ("rm"))->p, cvec (a), envp_);
}

/* ---- mk: the area's tests from its build's log */
static struct str *glob_re (struct str *pat)   /* tests.pl's shell glob as a pattern */
{
  struct str *o = s_of ("");
  long i;
  for (i = 0; i < pat->n; i++) {
    int c = pat->p[i];
    if (c == '*') s_cat (o, "[^/\\s]*");
    else if (c == '?') s_cat (o, "[^/\\s]");
    else { if (!is_word (c)) s_chr (o, '\\'); s_chr (o, c); }
  }
  return o;
}
static struct str *cat3 (char *a, struct str *b, char *c) { struct str *s = s_of (a); s_app (s, b); s_cat (s, c); return s; }
static int os_exists (struct str *obj, struct str *b)   /* -e "$obj/$b.os" (the match's groups kept) */
{
  struct caps *k = caps_save ();
  struct str *p = s_dup (obj);
  int r;
  s_chr (p, '/'); s_app (p, b); s_cat (p, ".os");
  r = f_exists ((char *) p->p);
  caps_load (k);
  return r;
}
/* the members of an ar archive, as ar t lists them (GNU's: the symbol table and the long names' none), else 0 */
static struct vec *ar_members (struct str *f)
{
  struct str *t = read_all ((char *) f->p), *names = 0;
  struct vec *v;
  long at = 8, thin;
  if (!t || t->n < 8) return 0;
  thin = msame (t->p, (unsigned char *) "!<thin>\n", 8);
  if (!thin && !msame (t->p, (unsigned char *) "!<arch>\n", 8)) return 0;
  v = v_new ();
  while (at + 60 <= t->n) {
    struct str *nm = s_sub (t, at, at + 16), *sz = s_sub (t, at + 48, at + 58);
    long size = 0, i, data = at + 60;
    for (i = 0; i < sz->n && is_digit (sz->p[i]); i++) size = size * 10 + (sz->p[i] - '0');
    nm = ssub (nm, " +$", "", "");
    if (s_is (nm, "/") || s_is (nm, "/SYM64/")) { at = data + size + (size & 1); continue; }
    if (s_is (nm, "//")) { names = s_sub (t, data, data + size); at = data + size + (size & 1); continue; }
    if (nm->n > 1 && nm->p[0] == '/' && is_digit (nm->p[1]) && names) {
      long off = 0, e;
      for (i = 1; i < nm->n && is_digit (nm->p[i]); i++) off = off * 10 + (nm->p[i] - '0');
      e = off;
      while (e < names->n && names->p[e] != '\n') e++;
      nm = s_sub (names, off, e);
    }
    if (nm->n && nm->p[nm->n - 1] == '/') nm = s_sub (nm, 0, nm->n - 1);
    v_push (v, nm);
    /* (a thin archive's members are files of their own: no data here) */
    at = thin ? data : data + size + (size & 1);
  }
  return v;
}
static struct vec *words (struct str *l)   /* split ' ' */
{
  struct vec *v = v_new ();
  long i = 0;
  while (i < l->n) {
    long b;
    while (i < l->n && is_space (l->p[i])) i++;
    if (i >= l->n) break;
    b = i;
    while (i < l->n && !is_space (l->p[i])) i++;
    v_push (v, s_sub (l, b, i));
  }
  return v;
}
static void out_list (char *head, struct vec *v)
{
  long i;
  o_str (head);
  for (i = 0; i < v->n; i++) { if (i) o_str (" "); o_s (v->v[i]); }
  o_str ("\n");
}
/* (an object the area's log or build.log makes of others, not of a source: a relocatable link, gcc -r -o
   csu/crt1-2.0.o csu/start.o ..., its inputs; strip -o libio/stdio-stripped.o libio/stdio.o, its input: a test's
   objects are theirs (libio's tst-stderr-compat, tst-fopen-compat, tst-stdio-static), glibc's startup (csu/) left
   out as crt1's) */
static void mk_made (struct hash *made, struct lines *ls, struct str *o)
{
  struct str *rp = cat3 (" -r -o ", o, "/(\\S+)\\.o "), *sp = cat3 ("^(?:\\S*-)?strip\\b.* -o ", o, "/(\\S+)\\.o "), *inp = cat3 ("^", o, "/(.*)\\.os?$");
  struct rx *rr, *rs, *ri;
  long i, j;
  s_app (sp, o); s_cat (sp, "/(\\S+)\\.o\\s*$");
  rr = rx_comp ((char *) rp->p, rp->n, "");
  rs = rx_comp ((char *) sp->p, sp->n, "");
  ri = rx_comp ((char *) inp->p, inp->n, "");
  for (i = 0; i < ls->n; i++) {
    struct str *l = ls->l[i];
    g_s = l->p;
    if (rx_exec (rr, l->p, l->n, 0) && !mf (l, " -c ", "")) {
      struct str *x, *rest;
      struct vec *in = v_new (), *w;
      g_s = l->p;
      rx_exec (rr, l->p, l->n, 0);
      x = g (1);
      mf (l, " -r -o \\S+ (.*)$", "");
      rest = g0 (1);
      w = words (rest);
      for (j = 0; j < w->n; j++) {
        struct str *y = w->v[j];
        if (y->n && y->p[0] == '-') continue;
        g_s = y->p;
        if (rx_exec (ri, y->p, y->n, 0)) v_push (in, g (1));
      }
      h_setp (made, x, in);
      continue;
    }
    g_s = l->p;
    if (rx_exec (rs, l->p, l->n, 0)) {
      struct vec *in = v_new ();
      struct str *x = g (1);
      v_push (in, g (2));
      h_setp (made, x, in);
    }
  }
}
static void mk_expand (struct hash *made, struct str *x, struct vec *ov)
{
  struct vec *in = h_pv (made, x);
  long i;
  if (!in) { v_push (ov, x); return; }
  for (i = 0; i < in->n; i++) { struct str *y = in->v[i]; if (!mf (y, "^csu/", "")) mk_expand (made, y, ov); }
}
static int cmd_mk (struct str *obj, struct str *area, struct str *pat)
{
  struct str *real = abs_path ((char *) obj->p), *re = glob_re (pat), *o, *logf, *aq = rx_quote (area);
  struct str *broken_pat, *link_pat, *pre_pat;
  struct rx *rbroken, *rlink, *rpre;
  struct hash *tests = h_new (), *objs = h_new (), *files = h_new (), *libs = h_new (), *broken = h_new (), *made = h_new ();
  struct lines *ls;
  struct vec *ks, *mem, *support, *all;
  long i, j;
  if (!real) real = s_of ("");
  o = cat3 ("(?:", rx_quote (obj), "|"); s_app (o, rx_quote (real)); s_chr (o, ')');
  /* make's own word for a test it could not make: its program or object */
  broken_pat = cat3 ("^make\\S*: \\*\\*\\* \\[\\S+: ", o, "/"); s_app (broken_pat, aq); s_cat (broken_pat, "/("); s_app (broken_pat, re); s_cat (broken_pat, "?)(?:\\.o)?\\] Error");
  link_pat = cat3 (" -o ", o, "/"); s_app (link_pat, aq); s_cat (link_pat, "/("); s_app (link_pat, re); s_cat (link_pat, ") ");
  pre_pat = cat3 ("^", o, "/");
  rbroken = rx_comp ((char *) broken_pat->p, broken_pat->n, "");
  rlink = rx_comp ((char *) link_pat->p, link_pat->n, "");
  rpre = rx_comp ((char *) pre_pat->p, pre_pat->n, "");
  logf = s_dup (obj); s_chr (logf, '/'); s_app (logf, area); s_cat (logf, ".log");
  ls = split_lines (read_or_die ("cannot open ", logf));
  mk_made (made, ls, o);
  { struct str *blog = s_dup (obj); s_cat (blog, "/build.log"); mk_made (made, split_lines (slurp (blog)), o); }
  for (i = 0; i < ls->n; i++) {
    struct str *l = ls->l[i], *t;
    struct vec *w, *ov, *fv, *av;
    g_s = l->p;
    if (rx_exec (rbroken, l->p, l->n, 0)) { h_set (broken, g0 (1), 1); continue; }
    if (mf (l, " -c ", "")) continue;
    g_s = l->p;
    if (!rx_exec (rlink, l->p, l->n, 0)) continue;
    t = g0 (1);
    if (mf (t, "\\.", "")) continue;
    h_set (tests, t, 1);
    ov = v_new (); fv = v_new (); av = v_new ();
    w = words (l);
    for (j = 0; j < w->n; j++) {
      struct str *x = w->v[j], *at = cat3 ("", area, "/");
      s_app (at, t);
      g_s = x->p;
      if (!rx_exec (rpre, x->p, x->n, 0)) continue;
      x = s_sub (x, rc[1], x->n);
      if (mf (x, "^csu/(?:S?crt1|crti|crtn|rcrt1|grcrt1)\\.o$", "") || s_eq (x, at)) continue;
      if (mf (x, "^(.*)\\.o$", "")) { mk_expand (made, g (1), ov); v_push (fv, x); }
      /* (a shared module of the test's own (tst-x-mod.so): its object, x.os, linked in) */
      else if (mf (x, "^(.*/(?!lib)[^/]+)\\.so$", "") && os_exists (obj, g (1))) {
        struct str *b = g (1);
        v_push (ov, b); v_push (fv, cat3 ("", b, ".os"));
      }
      /* (a library of glibc's as the static library a static program links) */
      else if (mf (x, "^(?:(.*)/)?lib(\\w+)\\.(?:so[.\\d]*|a)$", "")) {
        struct str *d = g0 (1), *n = g (2), *lb;
        if (mf (n, "^(?:c|c_nonshared|support|support_nonshared)$", "") || mf (x, "^elf/ld", "")) continue;
        lb = d->n ? cat3 ("", d, "/") : s_of ("");
        s_cat (lb, "lib"); s_app (lb, n);
        v_push (av, lb);
      }
    }
    h_setp (objs, t, ov); h_setp (files, t, fv); h_setp (libs, t, av);
  }
  /* delete $broken{$_} for keys %tests */
  {
    struct hash *bkeep = h_new ();
    for (i = 0; i < broken->keys->n; i++) { struct hent *e = broken->keys->v[i]; if (!h_has (tests, e->k)) h_set (bkeep, e->k, 1); }
    broken = bkeep;
  }
  {
    struct str *af = s_dup (obj);
    s_cat (af, "/support/libsupport_nonshared.a");
    mem = ar_members (af);
    if (!mem) {
      struct str *m = s_of ("ar: "); s_app (m, af); s_cat (m, ": No such file or directory\n");
      e_s (m);
      m = s_of ("tests: no libsupport_nonshared.a in "); s_app (m, obj); s_cat (m, "/support\n");
      die_status = 9;
      die_s (m);
    }
  }
  support = v_new ();
  for (i = 0; i < mem->n; i++) v_push (support, cat3 ("support/", ssub (mem->v[i], "\\.oS$", "", ""), ""));
  o_str ("# made by tests.pl from "); o_s (obj); o_str ("/"); o_s (area); o_str (".log\n");
  all = v_new ();
  for (i = 0; i < tests->keys->n; i++) v_push (all, ((struct hent *) tests->keys->v[i])->k);
  for (i = 0; i < broken->keys->n; i++) v_push (all, ((struct hent *) broken->keys->v[i])->k);
  v_sort_str (all);
  out_list ("TESTS := ", all);
  out_list ("TBROKEN := ", h_sorted (broken));
  ks = h_sorted (tests);
  for (i = 0; i < ks->n; i++) {
    struct str *t = ks->v[i];
    o_str ("TOBJS_"); o_s (t); out_list (" := ", h_pv (objs, t));
    o_str ("TFILES_"); o_s (t); out_list (" := ", h_pv (files, t));
    o_str ("TLIBS_"); o_s (t); out_list (" := ", h_pv (libs, t));
  }
  out_list ("SUPPORT := ", support);
  o_flush ();
  return 0;
}

/* ---- why: the line of a step's log that says why it failed */
static int cmd_why (struct str *f)
{
  struct str *t = read_all ((char *) f->p), *why = 0;
  struct lines *ls;
  struct vec *l = v_new ();
  long i;
  if (!t) { o_str ("no log\n"); o_flush (); return 0; }
  ls = split_lines (t);
  for (i = 0; i < ls->n; i++) {
    struct str *x = ssub (ls->l[i], "\\s+$", "", "");
    if (!mf (x, "\\S", "") || mf (x, "^make(?:\\[\\d+\\])?: (?:\\*\\*\\*|Entering|Leaving)", "") || mf (x, "^slot\\.sh: ", "")) continue;
    v_push (l, x);
  }
  /* (a tool's own message first, then an error's, else the last line) */
  for (i = l->n - 1; i >= 0 && !why; i--) if (mf (l->v[i], "^(?:c2ff|s2ff|ffsplit|fftext|mki|ttpc): ", "")) why = l->v[i];
  for (i = l->n - 1; i >= 0 && !why; i--) if (!mf (l->v[i], "^(?:sh|perl|qemu-\\S+|\\S*gcc) ", "") && mf (l->v[i], "error|undefined reference|cannot|timeout|Killed", "i")) why = l->v[i];
  if (!why) why = l->n ? l->v[l->n - 1] : s_of ("no output");
  why = ssub (why, "^\\s+", "", "");
  if (why->n > 200) { why = s_sub (why, 0, 200); s_cat (why, " ..."); }
  o_s (why); o_str ("\n");
  o_flush ();
  return 0;
}

/* ---- locales: the area's LOCALES */
static int cmd_locales (struct str *mk)
{
  struct str *c = read_or_die ("cannot open ", mk), *l;
  struct vec *w;
  long i;
  c = ssub (c, "\\\\\\n", "g", " ");
  if (!mf (c, "^LOCALES\\s*:?=([^\\n]*)", "m")) { o_flush (); return 0; }
  l = g0 (1);
  l = ssub (l, "#.*", "", "");
  /* (a make variable in the list, iconvdata's $(NULL) at its end: empty) */
  l = ssub (l, "\\$\\([^)]*\\)", "g", "");
  w = words (l);
  for (i = 0; i < w->n; i++) { o_s (w->v[i]); o_str ("\n"); }
  o_flush ();
  return 0;
}

/* ---- run: gcc's build of a test and ttpc's, on each CPU */
static int implarea;
static struct str *norm_pat, *norm_rep;
/* (and one printed without 0x, %016lx's 16 digits of a 48-bit address: aarch64's tst-sme-* print tpidr2 so) */
static struct str *unaddr (struct str *s) { return ssub (ssub (s, "\\b0x[0-9a-f]{6,}\\b", "g", "0x..."), "\\b0000[1-9a-f][0-9a-f]{11}\\b", "g", "0x..."); }
static struct str *unaddr5 (struct str *s) { return ssub (s, "\\b0x[0-9a-f]{5}\\b", "g", "0x..."); }
/* (and on riscv64 and arm a 5-digit one on both sides: gcc's static program's code and ttpc's both below
   0x100000, tst-sigcontext-get_pc's backtrace, debug's tst-backtrace2 to 6 on arm) */
static int low5;
static int has5 (struct str *s) { return mf (s, "\\b0x[0-9a-f]{5}\\b", ""); }
static struct str *norm (struct str *s) { return ssub (unaddr (s), (char *) norm_pat->p, "g", (char *) norm_rep->p); }
static struct str *tmpname (struct str *s) { return ssub (s, "(/[^/\\s\"']*?)[A-Za-z0-9]{6}(?=[/\\s\"'):]|\\z)", "g", "$1XXXXXX"); }
static struct str *sorted_tabs (struct str *s)
{
  struct vec *v = ssplit ("\\t", s, 0);
  struct str *o = s_of ("");
  long i;
  v_sort_str (v);
  for (i = 0; i < v->n; i++) { if (i) s_chr (o, ' '); s_app (o, v->v[i]); }
  return o;
}
static int implhead (struct str *a, struct str *b)
{
  if (!implarea) return 0;
  if (!mf (a, "^ +(?:\\t[A-Za-z_]\\w*)+$", "") || !mf (b, "^ +(?:\\t[A-Za-z_]\\w*)+$", "")) return 0;
  return s_eq (sorted_tabs (a), sorted_tabs (b));
}
static int same (struct str *a, struct str *b)
{
  struct vec *av, *bv;
  long i;
  a = norm (a); b = norm (b);
  if (s_eq (a, b)) return 1;
  av = ssplit ("\\n", a, 1); bv = ssplit ("\\n", b, 1);
  if (av->n != bv->n) return 0;
  for (i = 0; i < av->n; i++) {
    struct str *x = av->v[i], *y = bv->v[i], *xy;
    if (s_eq (x, y) || s_eq (tmpname (x), tmpname (y)) || implhead (x, y)) continue;
    xy = s_dup (x); s_app (xy, y);
    if (!((mf (xy, "0x\\.\\.\\.", "") || (low5 && has5 (x) && has5 (y))) && s_eq (unaddr5 (x), unaddr5 (y)))) return 0;
  }
  return 1;
}
static struct str *status_word (long s)
{
  if (s == 0) return s_of ("PASS");
  if (s == 77) return s_of ("UNSUPPORTED");
  if (s >= 128) return cat3 ("FAIL, signal ", s_num (s - 128), "");
  return s_of ("FAIL");
}
struct got { long st; struct str *out, *err; };
static int cmd_run (int argc, char **argv)
{
  struct str *dir = argv_s (argv, 2, argc), *t = argv_s (argv, 3, argc), *input = argv_s (argv, 4, argc), *run, *qemu, *tq;
  struct vec *envk = v_new (), *envv = v_new (), *slot = v_new (), *cpus = v_new (), *targs = v_new (), *diff = v_new ();
  struct got *got[2][64];
  long a = 5, i, b, c, q;
  implarea = mf (dir, "/(?:string|wcsmbs)/*$", "");
  while (a < argc && mf (s_of (argv[a]), "^([A-Z_][A-Z0-9_]*)=(.*)$", "s")) {
    /* (TMPDIR and TIMEOUTFACTOR are the run's own after them) */
    if (!s_is (g (1), "TMPDIR") && !s_is (g (1), "TIMEOUTFACTOR")) { v_push (envk, g (1)); v_push (envv, g (2)); }
    a++;
  }
  while (a < argc && !s_is (s_of (argv[a]), "--")) v_push (slot, s_of (argv[a++]));
  a++;
  qemu = argv_s (argv, a++, argc);
  low5 = s_is (qemu, "qemu-riscv64") || s_is (qemu, "qemu-arm");
  while (a < argc && !s_is (s_of (argv[a]), "--")) v_push (cpus, s_of (argv[a++]));
  /* (the test's arguments after a second --: make check's script's) */
  if (a < argc) a++;
  while (a < argc) v_push (targs, s_of (argv[a++]));
  /* (the slot command by its full path: each run is in a folder of its own) */
  for (i = 0; i < slot->n; i++) { struct str *x = slot->v[i]; if (f_exists ((char *) x->p)) { struct str *p = abs_path ((char *) x->p); slot->v[i] = p ? p : s_of (""); } }
  /* (the program's own name, test.ref or test-prog, as the test's) */
  tq = rx_quote (t);
  norm_pat = s_dup (tq); s_cat (norm_pat, "(?:\\.ref|-prog)\\b");
  norm_rep = s_of ("");
  for (i = 0; i < t->n; i++) { if (t->p[i] == '$' || t->p[i] == '\\') s_chr (norm_rep, '\\'); s_chr (norm_rep, t->p[i]); }
  run = cat3 ("", dir, "/"); s_app (run, t); s_cat (run, ".run");
  for (b = 0; b < 2; b++) {
    struct str *binf = cat3 ("", dir, "/"), *bin;
    s_app (binf, t); s_cat (binf, b == 0 ? ".ref" : "-prog");
    bin = abs_path ((char *) binf->p);
    if (!bin) bin = s_of ("");
    for (c = 0; c < cpus->n && c < 64; c++) {
      struct str *cpu = cpus->v[c], *cn = ssub (cpu, "[^\\w]+", "g", "_"), *out, *of, *ef, *rp;
      struct vec *av = v_new (), *ev = v_new ();
      long st, s, k;
      out = cat3 ("", dir, "/"); s_app (out, t); s_cat (out, b == 0 ? ".ref." : ".prog."); s_app (out, cn);
      of = cat3 ("", out, ".out"); ef = cat3 ("", out, ".err");
      rm_rf (run);
      if ((k = ts_mkdir ((char *) run->p)) < 0) die_errno ("cannot make ", run, -k);
      rp = abs_path ((char *) run->p);
      if (!rp) rp = s_dup (run);
      /* (in a folder of its own, its temporary files there too; the driver's timeouts scaled for qemu):
         sh goes there, opens the input and the outputs and runs the slot command */
      for (i = 0; envp_ && envp_[i]; i++) {
        struct str *e = s_of (envp_[i]);
        long keep = 1;
        for (q = 0; q < envk->n && keep; q++) { struct str *kk = envk->v[q]; if (e->n > kk->n && e->p[kk->n] == '=' && msame (e->p, kk->p, kk->n)) keep = 0; }
        if (keep && (mf (e, "^TMPDIR=", "") || mf (e, "^TIMEOUTFACTOR=", ""))) keep = 0;
        if (keep) v_push (ev, e);
      }
      for (q = 0; q < envk->n; q++) {
        long later, last = 1;
        for (later = q + 1; later < envk->n; later++) if (s_eq (envk->v[q], envk->v[later])) last = 0;
        if (last) { struct str *e = s_dup (envk->v[q]); s_chr (e, '='); s_app (e, envv->v[q]); v_push (ev, e); }
      }
      v_push (ev, cat3 ("TMPDIR=", rp, ""));
      v_push (ev, s_of ("TIMEOUTFACTOR=10"));
      v_push (av, s_of ("sh")); v_push (av, s_of ("-c"));
      v_push (av, s_of ("cd \"$1\" && exec < \"$2\" > \"$3\" 2> \"$4\" && shift 4 && exec \"$@\""));
      v_push (av, s_of ("sh")); v_push (av, run); v_push (av, input); v_push (av, of); v_push (av, ef);
      for (i = 0; i < slot->n; i++) v_push (av, slot->v[i]);
      /* (natively where the machine is the target: no qemu, one run each) */
      if (s_is (qemu, "native")) v_push (av, bin);
      else { v_push (av, qemu); v_push (av, s_of ("-cpu")); v_push (av, cpu); v_push (av, bin); }
      for (i = 0; i < targs->n; i++) v_push (av, targs->v[i]);
      st = ts_run ("/bin/sh", cvec (av), cvec (ev));
      s = st & 127 ? 128 + (st & 127) : (st >> 8) & 255;
      got[b][c] = alloc (sizeof (struct got));
      got[b][c]->st = s;
      got[b][c]->out = slurp (of);
      /* (slot.sh's own lines, where it waited for a slot, are no stderr of the test's) */
      got[b][c]->err = ssub (slurp (ef), "^slot\\.sh: .*\\n", "mg", "");
    }
  }
  rm_rf (run);
  /* (each CPU's run against gcc's on that CPU) */
  for (c = 0; c < cpus->n && c < 64; c++) {
    struct got *g2 = got[1][c], *want = got[0][c];
    struct str *who = cat3 ("ttpc's on ", cpus->v[c], "");
    if (g2->st != want->st) { struct str *m = s_dup (who); s_cat (m, ": exit "); s_app (m, s_num (g2->st)); s_cat (m, ", gcc's "); s_app (m, s_num (want->st)); v_push (diff, m); }
    else if (!same (g2->out, want->out)) v_push (diff, cat3 ("", who, ": other output"));
    else if (!same (g2->err, want->err)) v_push (diff, cat3 ("", who, ": other stderr"));
  }
  if (diff->n) {
    o_str ("differ: ");
    for (i = 0; i < diff->n; i++) { if (i) o_str ("; "); o_s (diff->v[i]); }
    o_str ("\n");
  } else {
    long s = cpus->n ? got[0][0]->st : 0;
    o_str ("equal: exit "); o_s (s_num (s)); o_str (" ("); o_s (status_word (s)); o_str (")");
    if (cpus->n > 1) { o_str (", on "); for (i = 0; i < cpus->n; i++) { if (i) o_str (" and "); o_s (cpus->v[i]); } }
    o_str ("\n");
  }
  o_flush ();
  return 0;
}

/* ---- table: the area's results */
static int cmd_table (int argc, char **argv)
{
  struct str *area = argv_s (argv, 2, argc), *target = argv_s (argv, 3, argc), *dir = argv_s (argv, 4, argc);
  struct vec *lines = v_new ();
  long w = 0, i, ne = 0, nd = 0, nn = 0, a;
  for (a = 5; a < argc; a++) { long n = slen (argv[a]); if (w < n) w = n; }
  for (a = 5; a < argc; a++) {
    struct str *t = s_of (argv[a]), *f = cat3 ("", dir, "/"), *r, *l;
    s_app (f, t); s_cat (f, ".result");
    r = chomp (slurp (f));
    if (!r->n) r = s_of ("not yet: no result");
    if (mf (r, "^equal", "")) ne++; else if (mf (r, "^differ", "")) nd++; else nn++;
    l = s_of ("  "); s_app (l, t);
    for (i = t->n; i < w; i++) s_chr (l, ' ');
    s_cat (l, "  "); s_app (l, r); s_chr (l, '\n');
    v_push (lines, l);
  }
  o_str ("tests-ref "); o_s (area); o_str (" ("); o_s (target); o_str ("): ");
  o_s (s_num (argc > 5 ? argc - 5 : 0)); o_str (" tests, "); o_s (s_num (ne)); o_str (" equal, "); o_s (s_num (nd)); o_str (" differ, "); o_s (s_num (nn)); o_str (" not yet\n");
  for (i = 0; i < lines->n; i++) o_s (lines->v[i]);
  o_flush ();
  return 0;
}

int tests_main (int argc, char **argv)
{
  struct str *cmd = argv_s (argv, 1, argc);
  envp_ = argv + argc + 1;
  if (s_is (cmd, "mk")) return cmd_mk (argv_s (argv, 2, argc), argv_s (argv, 3, argc), argv_s (argv, 4, argc));
  if (s_is (cmd, "why")) return cmd_why (argv_s (argv, 2, argc));
  if (s_is (cmd, "locales")) return cmd_locales (argv_s (argv, 2, argc));
  if (s_is (cmd, "run")) return cmd_run (argc, argv);
  if (s_is (cmd, "table")) return cmd_table (argc, argv);
  die_c ("usage: tests.pl mk|why|locales|run|table ...\n");
  return 255;
}
