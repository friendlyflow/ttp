/* Copyright (C) 2026 Nico Verrijdt
   This file is part of ttp. It is free software: you can redistribute it
   and/or modify it under the terms of the GNU General Public License as
   published by the Free Software Foundation, version 3 of the License.
   It comes with no warranty. See the file LICENSE for the full text.  */

/* cl_a.c (in cs.c): asm statements and the syscall idiom on the other targets: gen/c2ff.pl's asm_stmt_other, asm_ins_other, asm_x87, syscall_idiom_x86 and _arm */
static char *cl_asm_size;   /* x86_64: the size (l, q) of the register output's C type */
static char *cl_retreg (void)
{
  if (C->target == 1) return "rax";
  if (C->target == 2) return "x0";
  return "r0";
}
static char *cl_argreg (long j)
{
  static char *x86[] = { "rdi", "rsi", "rdx", "rcx", "r8", "r9" };
  if (C->target == 1) { if (j < 6) return x86[j]; return 0; }
  if (C->target == 2) { if (j < 8) return cl_cat ("x", cl_num (j)); return 0; }
  if (j < 4) return cl_cat ("r", cl_num (j));
  return 0;
}
static long cl_nargreg (void) { if (C->target == 1) return 6; if (C->target == 2) return 8; return 4; }
/* the callee-saved registers of the target, in order (x86_64 rbx rbp r12..r15; aarch64 x19..x29; riscv64 s0..s11;
   arm r4..r11): an asm function's code that names one (any width; x86_64's cpuid writes ebx) keeps it, saved first
   and restored last, as the ABI wants of a function (its caller's locals may be in them: ttpc -O's registers) */
static char *cl_keep_name (long i)
{
  static char *x86[] = { "rbx", "rbp", "r12", "r13", "r14", "r15" };
  if (C->target == 1) return x86[i];
  if (C->target == 2) return cl_cat ("x", cl_num (19 + i));
  if (C->target == 0) return cl_cat ("s", cl_num (i));
  return cl_cat ("r", cl_num (4 + i));
}
static long cl_keep_reg (char *s)
{
  static char *x86[] = { "rbx", "ebx", "bx", "bl", "bh", "cpuid", "rbp", "ebp", "bp", "bpl", 0 };
  static char *rv[] = { "fp", "x8", "x9", "x18", "x19", "x20", "x21", "x22", "x23", "x24", "x25", "x26", "x27", 0 };
  static long rvn[] = { 0, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11 };
  static char *arm[] = { "v1", "v2", "v3", "v4", "v5", "v6", "v7", "v8", "sb", "sl", "fp", 0 };
  static long armn[] = { 0, 1, 2, 3, 4, 5, 6, 7, 5, 6, 7 };
  long i = 0, v = 0;
  if (C->target == 1) {
    while (x86[i]) { if (cl_eq (s, x86[i])) return i < 6 ? 0 : 1; i++; }
    if (s[0] == 'r' && s[1] == '1' && s[2] >= '2' && s[2] <= '5' && (!s[3] || ((s[3] == 'd' || s[3] == 'w' || s[3] == 'b') && !s[4]))) return 2 + (s[2] - '2');
    return 0 - 1;
  }
  if (C->target == 0) { while (rv[i]) { if (cl_eq (s, rv[i])) return rvn[i]; i++; } }
  if (C->target == 3) { while (arm[i]) { if (cl_eq (s, arm[i])) return armn[i]; i++; } }
  if (C->target == 2 && cl_eq (s, "fp")) return 10;
  /* x19 w19 (aarch64), s0 (riscv64), r4 (arm): a letter, then the number */
  if (!s[0] || !cl_digit (s[1])) return 0 - 1;
  i = 1;
  while (cl_digit (s[i])) { v = v * 10 + (s[i] - '0'); i++; }
  if (s[i] || (s[1] == '0' && s[2])) return 0 - 1;
  if (C->target == 2 && (s[0] == 'x' || s[0] == 'w') && v >= 19 && v <= 29) return v - 19;
  if (C->target == 0 && s[0] == 's' && v <= 11) return v;
  if (C->target == 3 && s[0] == 'r' && v >= 4 && v <= 11) return v - 4;
  return 0 - 1;
}
static void cl_keep_scan (struct node *n, int *use)
{
  long i = 0, r = cl_keep_reg (cl_copy (n->text, n->len));
  if (r >= 0) use[r] = 1;
  while (i < n->count) { cl_keep_scan (n->kids[i], use); i++; }
}
static char *cl_hex (long v)
{
  static char *dg = "0123456789abcdef";
  struct cs_buf b;
  long sh = 28;
  int any = 0;
  cs_b_init (&b);
  cs_b_str (&b, "0x");
  while (sh >= 0) { long q = (v >> sh) & 15; if (q || any || !sh) { cs_b_byte (&b, dg[q]); any = 1; } sh -= 4; }
  return cl_copy (b.p, b.n);
}
/* an asm function's code (its body before ret): the callee-saved registers it names saved before it, restored after */
static void cl_asm_keep (struct cl_list *code)
{
  int use[12];
  char *nm[12];
  long i = 0, n = 0, mask = 0;
  struct cl_list *pre = cl_l ();
  while (i < 12) { use[i] = 0; i++; }
  i = 0;
  while (i < code->n) { cl_keep_scan (code->v[i], use); i++; }
  i = 0;
  while (i < 12) { if (use[i]) { nm[n] = cl_keep_name (i); n++; if (C->target == 3) mask = mask | (1L << (4 + i)); } i++; }
  if (!n) return;
  if (C->target == 3) {
    struct node *m = cl_n ("push");
    nd_add (m, cl_n (cl_hex (mask)));
    cl_push (pre, m);
    m = cl_n ("pop");
    nd_add (m, cl_n (cl_hex (mask)));
    cl_unshift (code, pre);
    cl_push (code, m);
    return;
  }
  if (C->target == 0) {
    long room = (8 * n + 15) / 16 * 16;
    struct node *m = cl_n ("addi");
    nd_add (m, cl_n (cl_num (0 - room)));
    nd_add (m, cl_n ("sp"));
    nd_add (m, cl_n ("sp"));
    cl_push (pre, m);
    i = 0;
    while (i < n) { m = cl_n ("sd"); nd_add (m, cl_n (cl_num (8 * i))); nd_add (m, cl_n (nm[i])); nd_add (m, cl_n ("sp")); cl_push (pre, m); i++; }
    cl_unshift (code, pre);
    i = 0;
    while (i < n) { m = cl_n ("ld"); nd_add (m, cl_n (cl_num (8 * i))); nd_add (m, cl_n ("sp")); nd_add (m, cl_n (nm[i])); cl_push (code, m); i++; }
    m = cl_n ("addi");
    nd_add (m, cl_n (cl_num (room)));
    nd_add (m, cl_n ("sp"));
    nd_add (m, cl_n ("sp"));
    cl_push (code, m);
    return;
  }
  i = 0;
  while (i < n) {
    struct node *m;
    if (C->target == 1) { m = cl_n ("pushq"); nd_add (m, cl_n (nm[i])); }
    else { m = cl_n ("str.pre"); nd_add (m, cl_n ("-16")); nd_add (m, cl_n ("sp")); nd_add (m, cl_n (nm[i])); }
    cl_push (pre, m);
    i++;
  }
  cl_unshift (code, pre);
  i = n - 1;
  while (i >= 0) {
    struct node *m;
    if (C->target == 1) { m = cl_n ("popq"); nd_add (m, cl_n (nm[i])); }
    else { m = cl_n ("ldr.post"); nd_add (m, cl_n ("16")); nd_add (m, cl_n ("sp")); nd_add (m, cl_n (nm[i])); }
    cl_push (code, m);
    i--;
  }
}
static long long cl_sysreg (char *rname0, int *ok)
{
  static char *nm[] = { "fpcr", "fpsr", "tpidr_el0", "tpidrro_el0", "ctr_el0", "tpidr2_el0", "dczid_el0", "midr_el1", "cntvct_el0", "cntfrq_el0", "id_aa64pfr0_el1", "id_aa64pfr1_el1", "id_aa64zfr0_el1", "id_aa64isar0_el1", "id_aa64isar1_el1", "id_aa64mmfr1_el1", 0 };
  static int v[] = { 3,3,4,4,0, 3,3,4,4,1, 3,3,13,0,2, 3,3,13,0,3, 3,3,0,0,1, 3,3,13,0,5, 3,3,0,0,7, 3,0,0,0,0, 3,3,14,0,2, 3,3,14,0,0, 3,0,0,4,0, 3,0,0,4,1, 3,0,0,4,4, 3,0,0,6,0, 3,0,0,6,1, 3,0,0,7,1 };
  char *r = cl_copy ((unsigned char *) rname0, cstrlen (rname0));
  long i = 0;
  *ok = 1;
  while (r[i]) { r[i] = cl_lower (r[i]); i++; }
  i = 0;
  while (nm[i]) {
    if (cl_eq (r, nm[i])) return ((long long) v[5 * i] << 14) | ((long long) v[5 * i + 1] << 11) | ((long long) v[5 * i + 2] << 7) | ((long long) v[5 * i + 3] << 3) | v[5 * i + 4];
    i++;
  }
  /* s3_3_c13_c0_2 */
  if (r[0] == 's' && cl_digit (r[1]) && r[2] == '_' && cl_digit (r[3]) && r[4] == '_' && r[5] == 'c') {
    long a = r[1] - '0', b = r[3] - '0', c = 0, d = 0, at = 6;
    while (cl_digit (r[at])) { c = c * 10 + (r[at] - '0'); at++; }
    if (r[at] == '_' && r[at + 1] == 'c') {
      at += 2;
      while (cl_digit (r[at])) { d = d * 10 + (r[at] - '0'); at++; }
      if (r[at] == '_' && cl_digit (r[at + 1]) && !r[at + 2]) return ((long long) a << 14) | (b << 11) | (c << 7) | (d << 3) | (r[at + 1] - '0');
    }
  }
  *ok = 0;
  return 0;
}
static int cl_is_hexnum (char *s) { long i = 2; if (!(s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) || !s[2]) return 0; while (s[i]) { if (!(cl_digit (s[i]) || (cl_lower (s[i]) >= 'a' && cl_lower (s[i]) <= 'f'))) return 0; i++; } return 1; }
/* %name of a register: its name, else 0 */
static char *cl_pct_reg (char *s)
{
  long i = 1;
  if (s[0] != '%' || !s[1]) return 0;
  while (s[i]) { if (!cl_alpha (s[i]) && !cl_digit (s[i])) return 0; i++; }
  return s + 1;
}
/* -?\d*(%name): its displacement ("" none) and register */
static int cl_x86_mem (char *s, char **disp, char **reg)
{
  long i = 0, e;
  if (s[i] == '-') i++;
  while (cl_digit (s[i])) i++;
  if (s[i] != '(' || s[i + 1] != '%') return 0;
  e = i + 2;
  while (cl_alpha (s[e]) || cl_digit (s[e])) e++;
  if (e == i + 2 || s[e] != ')' || s[e + 1]) return 0;
  *disp = cl_copy ((unsigned char *) s, i);
  *reg = cl_copy ((unsigned char *) s + i + 2, e - i - 2);
  return 1;
}
static int cl_all_pct (char **a, long na) { long i = 0; while (i < na) { if (!cl_pct_reg (a[i])) return 0; i++; } return 1; }
static struct node *cl_pct_node (char *op, char **a, long na)
{
  struct node *n = cl_n (op);
  long i = 0;
  while (i < na) { nd_add (n, cl_n (a[i] + 1)); i++; }
  return n;
}
static int cl_in_words (char *s, char **w) { long i = 0; while (w[i]) { if (cl_eq (s, w[i])) return 1; i++; } return 0; }
static int cl_r_reg (char *s) { long i = 1; if (s[0] != 'r' || !s[1]) return 0; while (s[i]) { if (!cl_digit (s[i])) return 0; i++; } return 1; }
/* the line without its C comments: support's .inst 0x9ac10000 /* subp x0, x0, x1 *\/ (MTE's address_diff, malloc's
   tst-memalign-2 ... on aarch64), whose comment were operands */
static char *cl_no_c_comments (char *line)
{
  long i = 0, w = 0, n = cstrlen (line);
  char *r = alloc (n + 1);
  while (i < n) {
    if (line[i] == '/' && line[i + 1] == '*') {
      long e = i + 2;
      while (e + 1 < n && !(line[e] == '*' && line[e + 1] == '/')) e++;
      if (e + 1 >= n) break;
      i = e + 2;
      r[w++] = ' ';
      continue;
    }
    r[w++] = line[i++];
  }
  while (w > 0 && (r[w - 1] == ' ' || r[w - 1] == '\t')) w--;
  r[w] = 0;
  return r;
}
long asmx_x86_init (char *shared, char *gnu, char *tables);
void asmx_x86_begin (void);
char *asmx_x86_line (char *line);
char *asmx_x86_error (void);
char *asmx_x86_tie (void);
static int cl_asmx_state;
/* s2ff's translation of an x86_64 line (asmx.c, s2ff compiled into csema), its words into o: 1, or 0; its
   forms are x86_64gnu.ff's and isa/x86_64.dec.ff's, beside the shared page; a line of two forms as short is
   said on stderr (csema: asm ambiguous: mnemonic taken other ...) */
char *asmx_a64_line (char *line);
char *asmx_a64_error (void);
void asmx_a64_begin (void);
/* the translator's ff text (two spaces a level) as nodes into o */
static void cl_asm_text_nodes (char *t, struct cl_list *o)
{
  long i = 0, depth[256], nst = 0;
  struct node *st[256];
  while (t[i]) {
    long a = i, d = 0, e;
    struct node *n;
    while (t[a] == ' ') a++;
    d = (a - i) / 2;
    e = a;
    while (t[e] && t[e] != '\n') e++;
    if (e > a) {
      n = cl_n (cl_copy ((unsigned char *) t + a, e - a));
      while (nst && depth[nst - 1] >= d) nst--;
      if (nst) nd_add (st[nst - 1], n); else cl_push (o, n);
      if (nst < 256) { st[nst] = n; depth[nst] = d; nst++; }
    }
    i = t[e] ? e + 1 : e;
  }
}
static int cl_asmx_line (char *line, struct cl_list *o)
{
  char *t, *tie;
  long i = 0, depth[256], nst = 0;
  struct node *st[256];
  if (!cl_asmx_state) {
    char *s = C->shared, *dir;
    long e = cstrlen (s);
    while (e > 0 && s[e - 1] != '/') e--;
    dir = e ? cl_copy ((unsigned char *) s, e) : "";
    cl_asmx_state = asmx_x86_init (s, cl_cat (dir, "x86_64gnu.ff"), cl_cat (dir, "isa/x86_64.dec.ff")) ? 1 : 2;
  }
  if (cl_asmx_state != 1) return 0;
  t = asmx_x86_line (line);
  if (!t) return 0;
  tie = asmx_x86_tie ();
  if (tie) { err_str ("csema: asm ambiguous: "); err_str (tie); err_str ("\n"); }
  /* its ff text: two spaces a level */
  while (t[i]) {
    long a = i, d = 0, e;
    struct node *n;
    while (t[a] == ' ') a++;
    d = (a - i) / 2;
    e = a;
    while (t[e] && t[e] != '\n') e++;
    if (e > a) {
      n = cl_n (cl_copy ((unsigned char *) t + a, e - a));
      while (nst && depth[nst - 1] >= d) nst--;
      if (nst) nd_add (st[nst - 1], n); else cl_push (o, n);
      if (nst < 256) { st[nst] = n; depth[nst] = d; nst++; }
    }
    i = t[e] ? e + 1 : e;
  }
  return 1;
}
static void cl_ins_other (char *line0, struct cl_list *o)
{
  long na;
  char *line = cl_no_c_comments (line0);
  char **v, *op, **a;
  if (!line[0]) return;
  v = cl_split_ws (line, &na);
  op = v[0];
  a = v + 1;
  na = na - 1;
  if (C->target == 2) {
    int ok;
    if (cl_eq (op, "mrs") && na == 2) { long long r = cl_sysreg (a[1], &ok); if (ok) { struct node *n = cl_n (op); nd_add (n, cl_num_node (r)); nd_add (n, cl_n (a[0])); cl_push (o, n); return; } }
    if (cl_eq (op, "msr") && na == 2) { long long r = cl_sysreg (a[0], &ok); if (ok) { struct node *n = cl_n (op); nd_add (n, cl_num_node (r)); nd_add (n, cl_n (a[1])); cl_push (o, n); return; } }
    if ((cl_eq (op, "brk") || cl_eq (op, "hlt") || cl_eq (op, "svc")) && na == 1) {
      char *x = a[0];
      if (x[0] == '#') x = x + 1;
      if (cl_is_hexnum (x)) { cl_push (o, cl_n1 (op, cl_num_node (cl_parse_num (x)))); return; }
      if (cl_all_digits (x)) { cl_push (o, cl_n1 (op, cl_n (x))); return; }
    }
    { static char *w[] = { "nop", "yield", "wfe", "wfi", "sev", "sevl", "isb", "clrex", 0 }; if (!na && cl_in_words (op, w)) { cl_push (o, cl_n (op)); return; } }
    if ((cl_eq (op, "dc") || cl_eq (op, "ic")) && na == 2 && a[1][0] == 'x' && cl_all_digits (a[1] + 1)) {
      char *z = cl_copy ((unsigned char *) a[0], cstrlen (a[0]));
      long i = 0;
      while (z[i]) { z[i] = cl_lower (z[i]); i++; }
      if (cl_eq (z, "cvau") || cl_eq (z, "ivau")) { cl_push (o, cl_n1 (cl_cat3 (op, ".", z), cl_n (a[1]))); return; }
    }
    if (cl_eq (op, ".inst") && na == 1) {
      if (cl_is_hexnum (a[0])) { cl_push (o, cl_n1 ("word", cl_num_node (cl_parse_num (a[0])))); return; }
      if (cl_all_digits (a[0])) { cl_push (o, cl_n1 ("word", cl_n (a[0]))); return; }
    }
    /* CALL_LIBC_ARM_ZA_DISABLE's: no frame notes in an asm function, x30 kept around a call */
    if (cl_starts (op, ".cfi_")) return;
    if (cl_eq (op, "mov") && na == 2 && a[0][0] == 'x' && a[0][1] && cl_all_digits (a[0] + 1) && a[1][0] == 'x' && a[1][1] && cl_all_digits (a[1] + 1)) { cl_push (o, cl_ins ("orr", a[1], "xzr", a[0])); return; }
    if (cl_eq (op, "bl") && na == 1) {
      long i = 0;
      while (a[0][i] && (cl_alpha (a[0][i]) || cl_digit (a[0][i]) || a[0][i] == '_')) i++;
      if (i && !a[0][i]) { cl_push (o, cl_n1 ("bl", cl_n1 ("rel", cl_n (a[0])))); return; }
    }
    /* a float or a double loaded from a memory operand (feraiseexcept's ldr s0, %1) */
    if (cl_eq (op, "ldr") && na == 2 && (a[0][0] == 's' || a[0][0] == 'd') && a[0][1] && cl_all_digits (a[0] + 1) && a[1][0] == '[' && a[1][1] == 'x') {
      long e = 2;
      while (cl_digit (a[1][e])) e++;
      if (e > 2 && a[1][e] == ']' && !a[1][e + 1]) {
        struct node *l = cl_n (a[0][0] == 's' ? "ldr.s" : "ldr.d");
        nd_add (l, cl_n ("0"));
        nd_add (l, cl_n (cl_copy ((unsigned char *) a[1] + 1, e - 1)));
        nd_add (l, cl_n (a[0]));
        cl_push (o, l);
        return;
      }
    }
    if (cl_eq (op, "hint") && na == 1) {
      char *x = a[0];
      if (x[0] == '#') x = x + 1;
      if (cl_all_digits (x)) {
        long long h = cl_parse_num (x);
        char *w = 0;
        if (h == 0) w = "nop"; else if (h == 1) w = "yield"; else if (h == 25) w = "paciasp"; else if (h == 29) w = "autiasp"; else if (h == 32) w = "bti"; else if (h == 34) w = "bti.c"; else if (h == 36) w = "bti.j"; else if (h == 38) w = "bti.jc"; else if (h == 40) w = "chkfeat";
        if (w) { cl_push (o, cl_n (w)); return; }
      }
    }
    if ((cl_eq (op, "dmb") || cl_eq (op, "dsb")) && na == 1) {
      static char *b[] = { "oshld", "oshst", "osh", "nshld", "nshst", "nsh", "ishld", "ishst", "ish", "ld", "st", "sy", 0 };
      static int bv[] = { 1, 2, 3, 5, 6, 7, 9, 10, 11, 13, 14, 15 };
      char *z = cl_copy ((unsigned char *) a[0], cstrlen (a[0]));
      long i = 0;
      while (z[i]) { z[i] = cl_lower (z[i]); i++; }
      i = 0;
      while (b[i]) { if (cl_eq (z, b[i])) { cl_push (o, cl_n1 (op, cl_num_node (bv[i]))); return; } i++; }
    }
    if ((cl_eq (op, "fadd") || cl_eq (op, "fsub") || cl_eq (op, "fmul") || cl_eq (op, "fdiv")) && na == 3 && (a[0][0] == 's' || a[0][0] == 'd') && a[0][0] == a[1][0] && a[0][0] == a[2][0] && cl_all_digits (a[0] + 1) && cl_all_digits (a[1] + 1) && cl_all_digits (a[2] + 1)) {
      char w[2];
      w[0] = a[0][0];
      w[1] = 0;
      cl_push (o, cl_ins (cl_cat3 (op, ".", cl_copy ((unsigned char *) w, 1)), a[2], a[1], a[0]));
      return;
    }
  } else if (C->target == 3) {
    static char *words1[] = { "uqsub8", "uadd8", "sel", "clz", "rev", "rev16", "rbit", 0 };
    static char *words2[] = { "and", "eor", "orr", "bic", "add", "sub", "rsb", 0 };
    if (cl_in_words (op, words1) && na >= 2) {
      long i = 0;
      int ok = 1;
      while (i < na) { if (!cl_r_reg (a[i])) ok = 0; i++; }
      if (ok) {
        struct node *n = cl_n (op);
        i = na - 1;
        while (i >= 0) { nd_add (n, cl_n (a[i])); i--; }
        cl_push (o, n);
        return;
      }
    }
    if (cl_in_words (op, words2) && na == 5 && cl_r_reg (a[0]) && cl_r_reg (a[1]) && cl_r_reg (a[2]) && (cl_eq (a[3], "lsl") || cl_eq (a[3], "lsr") || cl_eq (a[3], "asr") || cl_eq (a[3], "ror")) && a[4][0] == '#' && cl_all_digits (a[4] + 1)) {
      struct node *n = cl_n (cl_cat3 (op, ".", a[3]));
      nd_add (n, cl_n (a[4] + 1));
      nd_add (n, cl_n (a[2]));
      nd_add (n, cl_n (a[1]));
      nd_add (n, cl_n (a[0]));
      cl_push (o, n);
      return;
    }
    if (cl_eq (op, "vmrs") && na == 2 && cl_r_reg (a[0]) && cl_eq (a[1], "fpscr")) { cl_push (o, cl_n1 ("vmrs", cl_n (a[0]))); return; }
    if (cl_eq (op, "vmsr") && na == 2 && cl_eq (a[0], "fpscr") && cl_r_reg (a[1])) { cl_push (o, cl_n1 ("vmsr", cl_n (a[1]))); return; }
    if ((cl_eq (op, "ldc") || cl_eq (op, "ldcl")) && na == 3 && cl_eq (a[0], "p10") && cl_eq (a[1], "cr0") && a[2][0] == '[' && a[2][1] == 'r') {
      long l = cstrlen (a[2]);
      if (a[2][l - 1] == ']') {
        cl_push (o, cl_ins ("vldr.32", "0", cl_copy ((unsigned char *) a[2] + 1, l - 2), cl_eq (op, "ldc") ? "s0" : "s1"));
        return;
      }
    }
    if (cl_eq (op, "cdp") && na == 6 && cl_eq (a[0], "p10") && (cl_eq (a[1], "8") || cl_eq (a[1], "3")) && cl_eq (a[2], "cr0") && cl_eq (a[3], "cr0") && cl_eq (a[4], "cr0") && (cl_eq (a[5], "0") || cl_eq (a[5], "1"))) {
      cl_push (o, cl_ins (cl_eq (a[1], "8") ? "vdiv.f32" : "vadd.f32", cl_eq (a[5], "1") ? "s1" : "s0", "s0", "s0"));
      return;
    }
    if (cl_eq (op, "mrc") && na == 6 && cl_eq (a[0], "p10") && cl_eq (a[1], "7") && cl_r_reg (a[2]) && cl_eq (a[3], "cr1") && cl_eq (a[4], "cr0") && cl_eq (a[5], "0")) { cl_push (o, cl_n1 ("vmrs", cl_n (a[2]))); return; }
  } else if (C->target == 1) {
    static char *words0[] = { "fwait", "hlt", "pause", "nop", "cpuid", "xgetbv", "rdtsc", "mfence", "lfence", "sfence", "fnclex", "fpatan", "syscall", 0 };
    static char *wf[] = { "fnstcw", "fldcw", "fnstsw", "fstcw", "fstsw", 0 };
    static char *wm[] = { "ldmxcsr", "stmxcsr", "fldenv", "fnstenv", 0 };
    static char *wb[] = { "bsr", "bsf", "bswap", "xchg", "lzcnt", "tzcnt", "popcnt", 0 };
    static char *wa[] = { "addl", "addq", "adcl", "adcq", "subl", "subq", "sbbl", "sbbq", "andl", "andq", "orl", "orq", "xorl", "xorq", 0 };
    char *disp, *rg;
    if (cl_eq (op, ".byte") && na) {
      long i = 0;
      int ok = 1;
      while (i < na) { if (!cl_is_hexnum (a[i]) && !cl_all_digits (a[i])) ok = 0; i++; }
      if (ok) { i = 0; while (i < na) { cl_push (o, cl_n1 ("byte", cl_n (a[i]))); i++; } return; }
    }
    if (!na && cl_in_words (op, words0)) { cl_push (o, cl_n (op)); return; }
    if (cl_in_words (op, wf) && na == 1 && cl_x86_mem (a[0], &disp, &rg) && (!disp[0] || cl_eq (disp, "0")) && !cl_eq (rg, "rsp") && !cl_eq (rg, "rbp") && !cl_eq (rg, "r12") && !cl_eq (rg, "r13")) {
      char *nm = op;
      struct node *n;
      if (!(rg[0] == 'r' && cl_digit (rg[1]))) nm = cl_cat (nm, ".n");
      n = cl_n (cl_cat (nm, ".m0"));
      nd_add (n, cl_n ("0"));
      nd_add (n, cl_n (rg));
      cl_push (o, n);
      return;
    }
    /* the status word to ax (an "=a" output of 16 bits: libc_fetestexcept_387's fnstsw %0) */
    if ((cl_eq (op, "fnstsw") || cl_eq (op, "fstsw")) && na == 1 && cl_eq (a[0], "%ax")) { cl_push (o, cl_n1 (cl_cat (op, ".ai"), cl_n ("ax"))); return; }
    /* (and with no operand, which GNU as takes as %ax: libm-test-support's fpstack_test, asm ("fnstsw" : "=a" (sw))) */
    if ((cl_eq (op, "fnstsw") || cl_eq (op, "fstsw")) && !na) { cl_push (o, cl_n1 (cl_cat (op, ".ai"), cl_n ("ax"))); return; }
    if ((cl_eq (op, "xchgl") || cl_eq (op, "xchgq")) && na == 2) {
      long m = 0 - 1;
      if (cl_x86_mem (a[0], &disp, &rg)) m = 0; else if (cl_x86_mem (a[1], &disp, &rg)) m = 1;
      if (m >= 0 && cl_pct_reg (a[1 - m])) {
        struct node *n = cl_n (cl_cat (op, ".mr"));
        nd_add (n, cl_n (cl_pct_reg (a[1 - m])));
        nd_add (n, cl_n (cs_pick (!disp[0], "0", disp)));
        nd_add (n, cl_n (rg));
        cl_push (o, n);
        return;
      }
    }
    if (na && cl_all_pct (a, na)) {
      char *ov = op;
      if (cl_in_words (ov, wb) && cl_asm_size) ov = cl_cat (ov, cl_asm_size);
      {
        long m = cstrlen (ov);
        if (m > 1 && (ov[m - 1] == 'l' || ov[m - 1] == 'q')) {
          char *base = cl_copy ((unsigned char *) ov, m - 1);
          if (cl_in_words (base, wb)) { cl_push (o, cl_pct_node (ov, a, na)); return; }
        }
      }
    }
    if ((cl_eq (op, "divq") || cl_eq (op, "mulq")) && na == 1 && cl_pct_reg (a[0])) { cl_push (o, cl_pct_node (op, a, 1)); return; }
    if (cl_in_words (op, wa) && na == 2 && cl_all_pct (a, 2)) { cl_push (o, cl_pct_node (op, a, 2)); return; }
    if ((cl_eq (op, "mov") || cl_eq (op, "movl") || cl_eq (op, "movq")) && na == 2 && cl_starts (a[0], "%fs:") && cl_all_digits (a[0] + 4)) {
      char *sz = op + 3, *dst = cl_pct_reg (a[1]);
      if (!sz[0] && cl_asm_size) sz = cl_asm_size;
      if (sz[0] && dst && (cl_eq (dst, "rax") || cl_eq (dst, "rbx") || cl_eq (dst, "rcx") || cl_eq (dst, "rdx") || cl_eq (dst, "rsi") || cl_eq (dst, "rdi"))) {
        cl_push (o, cl_n ("fs"));
        if (sz[0] == 'l') {
          struct node *n = cl_n ("movl.n.a32");
          nd_add (n, cl_n (a[0] + 4));
          nd_add (n, cl_n (cl_cat ("e", dst + 1)));
          cl_push (o, n);
        } else {
          struct node *n = cl_n ("movq.a32");
          nd_add (n, cl_n (a[0] + 4));
          nd_add (n, cl_n (dst));
          cl_push (o, n);
        }
        return;
      }
    }
    if (((( cl_eq (op, "vfmadd213ss") || cl_eq (op, "vfmadd213sd")) && na == 3) || ((cl_eq (op, "vfmaddss") || cl_eq (op, "vfmaddsd")) && na == 4)) && cl_all_pct (a, na)) {
      long i = 0;
      int ok = 1;
      while (i < na) { if (!cl_starts (a[i], "%xmm") || !cl_all_digits (a[i] + 4)) ok = 0; i++; }
      if (ok) { cl_push (o, cl_pct_node (cl_cat (op, ".vex3"), a, na)); return; }
    }
    /* (fraiseexcpt's divss_inline_asm) */
    if (cl_eq (op, "divss") && na == 2 && a[0][0] == '%' && a[0][1] == 'x' && a[0][2] == 'm' && a[1][0] == '%' && a[1][1] == 'x' && a[1][2] == 'm') {
      struct node *m = cl_n ("divss");
      nd_add (m, cl_n (a[0] + 1));
      nd_add (m, cl_n (a[1] + 1));
      cl_push (o, m);
      return;
    }
    if (cl_in_words (op, wm) && na == 1 && cl_x86_mem (a[0], &disp, &rg)) {
      struct node *n = cl_n (cl_cat (op, ".m"));
      nd_add (n, cl_n (cs_pick (!disp[0], "0", disp)));
      nd_add (n, cl_n (rg));
      cl_push (o, n);
      return;
    }
    if (cl_asmx_line (line, o)) return;
  }
  /* (aarch64: the shared translator's reader, asmx.c's asmx_a64_line: a local label, b.cond, cbz, add sub cmp ...) */
  if (C->target == 2) {
    char *t = asmx_a64_line (line);
    if (t) { cl_asm_text_nodes (t, o); return; }
    { char *e = asmx_a64_error (); if (e) cl_fail (cl_cat3 ("the asm instruction (", e, ")"), line); }
  }
  cl_fail ("the asm instruction", line);
}
static void cl_asm_tail (char *fn, struct cl_list *d) { (void) fn; (void) d; }
static char *cl_asm_name (struct cl_asm *p, char *extra)
{
  struct cs_buf nm, sg;
  long j = 0;
  char *name, *sig, *old;
  cs_b_init (&nm);
  cl_name_clean (&nm, cl_cat ("__asm_", p->tmpl));
  cs_b_byte (&nm, '_');
  while (j < p->noc) { cl_alnum (&nm, p->oc[j]); j++; }
  if (extra || C->target) cs_b_byte (&nm, '_');
  j = 0;
  while (j < p->nic) { cl_alnum (&nm, p->ic[j]); j++; }
  if (extra) { cs_b_byte (&nm, '_'); cs_b_str (&nm, extra); }
  name = cl_copy (nm.p, nm.n);
  cs_b_init (&sg);
  cs_b_str (&sg, p->tmpl);
  cs_b_str (&sg, " : ");
  j = 0;
  while (j < p->noc) { if (j) cs_b_byte (&sg, ' '); cs_b_str (&sg, p->oc[j]); j++; }
  cs_b_str (&sg, " : ");
  j = 0;
  while (j < p->nic) { if (j) cs_b_byte (&sg, ' '); cs_b_str (&sg, p->ic[j]); j++; }
  if (extra) { cs_b_str (&sg, " : "); cs_b_str (&sg, extra); }
  sig = cl_copy (sg.p, sg.n);
  old = cl_get (&C->asmsig, name);
  if (old && !cl_eq (old, sig)) return cl_asm_sha_name (name, sig);
  cl_put (&C->asmsig, name, sig);
  return name;
}
static char cl_x87_size (struct cs_ex *o)
{
  char *w = cl_tword (o);
  if (cl_eq (w, "long double")) return 't';
  if (cl_eq (w, "double")) return 'l';
  if (cl_eq (w, "float")) return 's';
  cl_fail ("an x87 asm operand of a", w);
  return 0;
}
/* the address of an x87 asm operand: a variable's own; else (an input of a value, __powl_helper's
   "0" (w_lo / (1.0L + w_hi)) and "u" (1.0L)) a local of its type set to it first, __x87_1, __x87_2 ... of its function,
   as gcc computes such an input before it loads it on the x87's stack */
static char *cl_x87_fn;
static long cl_x87_n;
static struct node *cl_x87_addr (struct cs_ex *e, struct cl_list *o)
{
  struct cs_ex *s = cl_strip (e);
  struct cl_list *all;
  char *nm;
  if (s->k == E_REF || s->k == E_MEM || s->k == E_IDX || (s->k == E_UN && cl_name_is (s, "*"))) return cl_n1 ("address", cl_atom (e));
  if (!C->cur_fn) cl_fail ("an x87 asm operand that is no variable", 0);
  if (!cl_x87_fn || !cl_eq (cl_x87_fn, C->cur_fn)) { cl_x87_fn = C->cur_fn; cl_x87_n = 0; }
  /* (past a C local of that name) */
  do { cl_x87_n++; nm = cl_cat ("__x87_", cl_num (cl_x87_n)); } while (cl_val (&C->localname, nm));
  all = cl_ct (e->t);
  cl_itemx (e, all);
  cl_push (o, cl_nl (cl_cat (nm, ":"), all));
  return cl_n1 ("address", cl_n (nm));
}
static void cl_x87 (struct cs_st *n, struct cl_asm *p, struct cl_list *o)
{
  struct cs_ex **ops = n->ops;
  long t0 = 0 - 1, un = 0 - 1, j = 0, order[3], nord = 0, k = 0;
  struct cl_list *code = cl_l ();
  char sz[8], *tmpl = p->tmpl;
  int blank = 1;
  if (p->noc != 1 || !(cl_eq (p->oc[0], "=t") || cl_eq (p->oc[0], "=&t"))) cl_fail ("the asm constraints of the x87", p->oc[0]);
  while (j < p->nic) {
    char *c = p->ic[j];
    if ((cl_eq (c, "0") || cl_eq (c, "t")) && t0 < 0) t0 = 1 + j;
    else if (cl_eq (c, "u") && un < 0) un = 1 + j;
    else cl_fail ("the asm constraint of the x87", c);
    j++;
  }
  j = 0;
  while (tmpl[j]) { if (!cl_space (tmpl[j])) blank = 0; j++; }
  if (blank) {
    struct cl_list *in = cl_l ();
    if (t0 < 0 || un >= 0) cl_fail ("an empty x87 asm statement but of 0", 0);
    cl_push (in, cl_atom (ops[t0]));
    if (!cl_eq (cl_tword (ops[0]), cl_tword (ops[t0]))) { struct node *c = cl_cast_node (cl_ct (ops[0]->t), in); in = cl_l (); cl_push (in, c); }
    cl_itemx (ops[0], o);
    cl_push (o, cl_n ("="));
    cl_append (o, in);
    return;
  }
  {
    struct cs_ex *e = cl_strip (ops[0]);
    if (!(e->k == E_REF || e->k == E_MEM || e->k == E_IDX || (e->k == E_UN && cl_name_is (e, "*")))) cl_fail ("an x87 asm output that is no variable", 0);
  }
  if (un >= 0) { order[nord] = un; nord++; }
  if (t0 >= 0) { order[nord] = t0; nord++; }
  order[nord] = 0;
  nord++;
  j = 0;
  while (j < nord) { sz[j] = cl_x87_size (ops[order[j]]); j++; }
  sz[nord] = 0;
  while (k < nord - 1) {
    struct node *m = cl_n (cl_cat3 ("fld", cl_copy ((unsigned char *) sz + k, 1), ".m"));
    nd_add (m, cl_n ("0"));
    nd_add (m, cl_n (cl_argreg (k)));
    cl_push (code, m);
    k++;
  }
  {
    /* %% to %; its instructions, ; apart */
    struct cs_buf b;
    char *t;
    static char *words0[] = { "fpatan", "frndint", "f2xm1", "fscale", "fyl2x", "fyl2xp1", "fxtract", "fld1", "fldz", "fchs", "fabs", "fsqrt", "fprem", "fprem1", 0 };
    static char *words1[] = { "fld", "fxch", "fadd", "fsub", "fmul", "fdiv", 0 };
    static char *words2[] = { "faddp", "fmulp", "fsubp", "fsubrp", "fdivp", "fdivrp", 0 };
    cs_b_init (&b);
    j = 0;
    while (tmpl[j]) { if (tmpl[j] == '%' && tmpl[j + 1] == '%') j++; cs_b_byte (&b, tmpl[j]); j++; }
    t = cl_copy (b.p, b.n);
    j = 0;
    while (t[j]) {
      long e = j, na;
      char *line, **v;
      while (t[e] && t[e] != ';') e++;
      line = cl_copy ((unsigned char *) t + j, e - j);
      v = cl_split_ws (line, &na);
      if (na) {
        char *op = v[0];
        long st = 0 - 1;
        if (na == 2 && cl_starts (v[1], "%st")) {
          char *r = v[1] + 3;
          if (!r[0]) st = 0;
          else if (r[0] == '(' && cl_digit (r[1]) && r[2] == ')' && !r[3]) st = r[1] - '0';
        }
        if (cl_in_words (op, words0) && na == 1) cl_push (code, cl_n (op));
        else if (cl_eq (op, "fstp") && st >= 0) {
          if (st == 0) cl_push (code, cl_n ("fstp.st0"));
          else cl_push (code, cl_n1 ("fstp", cl_n (cl_cat ("st", cl_num (st)))));
        }
        else if (cl_in_words (op, words1) && st >= 0) cl_push (code, cl_n1 (op, cl_n (cl_cat ("st", cl_num (st)))));
        else if (cl_in_words (op, words2) && na == 1) cl_push (code, cl_n1 (op, cl_n ("st1")));
        else cl_fail ("the x87 asm instruction", line);
      }
      j = e;
      if (t[j] == ';') j++;
    }
  }
  {
    struct node *m = cl_n (cl_cat3 ("fstp", cl_copy ((unsigned char *) sz + nord - 1, 1), ".m"));
    nd_add (m, cl_n ("0"));
    nd_add (m, cl_n (cl_argreg (nord - 1)));
    cl_push (code, m);
  }
  if (un >= 0 && !p->clob1) cl_push (code, cl_n ("fstp.st0"));
  {
    char *name = cl_asm_name (p, sz);
    struct cl_list *args = cl_l ();
    if (!cl_val (&C->asmfn, name)) {
      struct cl_list *d = cl_l ();
      cl_set (&C->asmfn, name);
      /* (F-34 (A), L1: an asm statement's function, its folder's own: two csema runs do not know each other's signatures of one name) */
      if (!T->cxx) cl_push (d, cl_n ("static"));
      cl_push (d, cl_n ("asm"));
      cl_push (d, cl_n1 ("comment", cl_n (cl_cat3 ("glibc's asm statement \"", tmpl, "\" of the x87"))));
      cl_asm_keep (code);
      cl_append (d, code);
      cl_push (d, cl_n ("ret"));
      cl_out (cl_nl (cl_cat (name, ":"), d));
    }
    j = 0;
    while (j < nord) { cl_push (args, cl_x87_addr (ops[order[j]], o)); j++; }
    cl_push (o, cl_nl (name, args));
  }
}
/* an empty asm statement of x87 inputs alone ("f"): an asm function of their addresses (rdi rsi ...) that loads
   each (fld of its format: flds fldl fldt) and pops them all */
static void cl_x87_in (struct cs_st *n, struct cl_asm *p, struct cl_list *o)
{
  struct cs_ex **ops = n->ops;
  struct cl_list *code = cl_l (), *args = cl_l ();
  char *sz = alloc (n->nops + 1), *name;
  long j = 0;
  if (n->nops > 6) cl_fail ("an asm statement with too many operands", 0);
  while (j < n->nops) {
    struct node *m;
    sz[j] = cl_x87_size (ops[j]);
    m = cl_n (cl_cat3 ("fld", cl_copy ((unsigned char *) sz + j, 1), ".m"));
    nd_add (m, cl_n ("0"));
    nd_add (m, cl_n (cl_argreg (j)));
    cl_push (code, m);
    j++;
  }
  sz[j] = 0;
  j = 0;
  while (j < n->nops) { cl_push (code, cl_n ("fstp.st0")); j++; }
  name = cl_asm_name (p, sz);
  if (!cl_val (&C->asmfn, name)) {
    struct cl_list *d = cl_l ();
    cl_set (&C->asmfn, name);
    /* (F-34 (A), L1: an asm statement's function, its folder's own: two csema runs do not know each other's signatures of one name) */
    if (!T->cxx) cl_push (d, cl_n ("static"));
    cl_push (d, cl_n ("asm"));
    cl_push (d, cl_n1 ("comment", cl_n ("glibc's empty asm statement of x87 inputs (\"f\"): each loaded, then popped")));
    cl_append (d, code);
    cl_push (d, cl_n ("ret"));
    cl_out (cl_nl (cl_cat (name, ":"), d));
  }
  j = 0;
  while (j < n->nops) { cl_push (args, cl_x87_addr (ops[j], o)); j++; }
  cl_push (o, cl_nl (name, args));
}
/* an asm statement of more register outputs than the return register and x86_64's second (xz's range
   decoder): an asm function of the operands' addresses and values, in the arguments' order (past the
   argument registers on the stack, as the ABI has them). It keeps the argument registers on its stack,
   saves the callee-saved registers it gives operands, loads each input and "+" output into its register,
   runs the template, and stores each output through its address; called as a statement */
enum { AM_OUT, AM_INOUT, AM_IN, AM_MATCH, AM_MEM, AM_CONST };
static char *cl_x86_sub (char *r, long size)
{
  static char *q[] = { "rax", "rbx", "rcx", "rdx", "rsi", "rdi", "rbp", 0 };
  static char *l[] = { "eax", "ebx", "ecx", "edx", "esi", "edi", "ebp" };
  static char *w[] = { "ax", "bx", "cx", "dx", "si", "di", "bp" };
  static char *b[] = { "al", "bl", "cl", "dl", "sil", "dil", "bpl" };
  long i = 0;
  if (size == 8) return r;
  while (q[i]) {
    if (cl_eq (r, q[i])) return size == 4 ? l[i] : size == 2 ? w[i] : b[i];
    i++;
  }
  return cl_cat (r, size == 4 ? "d" : size == 2 ? "w" : "b");
}
static char *cl_a64_sub (char *r, long size) { if (size == 8) return r; return cl_cat ("w", r + 1); }
static char *cl_x86_canon (char *c)
{
  static char *q[] = { "rax", "rbx", "rcx", "rdx", "rsi", "rdi", "rbp", 0 };
  long i = 0, n;
  if (c[0] == '%') c = c + 1;
  while (q[i]) {
    if (cl_eq (c, q[i]) || cl_eq (c, cl_x86_sub (q[i], 4)) || cl_eq (c, cl_x86_sub (q[i], 2)) || cl_eq (c, cl_x86_sub (q[i], 1))) return q[i];
    i++;
  }
  n = cstrlen (c);
  if (c[0] == 'r' && n > 2 && (c[n - 1] == 'd' || c[n - 1] == 'w' || c[n - 1] == 'b')) return cl_copy ((unsigned char *) c, n - 1);
  return c;
}
static int cl_asm_multi_needed (struct cl_asm *p)
{
  long i = 0, nr = 0;
  int plus2 = 0;
  if (C->target != 1 && C->target != 2) return 0;
  while (i < p->noc) {
    char *k = cl_constraint_clean (p->oc[i]);
    if (cl_eq (k, "r") || cl_eq (k, "rm") || cl_eq (k, "g") || cl_eq (k, "q")) { nr++; if (nr == 2 && cl_has_plus (p->oc[i])) plus2 = 1; }
    i++;
  }
  if (C->target == 2) return nr >= 2;
  return nr >= 3 || (nr == 2 && plus2);
}
static void cl_asm_multi (struct cs_st *n, struct cl_asm *p, struct cl_list *o)
{
  struct cs_ex **ops = n->ops;
  long nops = n->nops, i = 0, j, nargs = 0, ncs = 0, npool, frame = 0;
  int x86 = C->target == 1;
  long *kind = alloc ((nops + 1) * sizeof (long)), *argk = alloc ((nops + 1) * sizeof (long)), *size = alloc ((nops + 1) * sizeof (long)), *match = alloc ((nops + 1) * sizeof (long));
  char **reg = alloc ((nops + 1) * sizeof (char *)), **text = alloc ((nops + 1) * sizeof (char *));
  long long *cval = alloc ((nops + 1) * sizeof (long long));
  static char *pool86[] = { "rcx", "rdx", "rsi", "rdi", "r8", "r9", "r10", "rax", "rbx", "r12", "r13", "r14", "r15", 0 };
  static char *cs86[] = { "rbx", "r12", "r13", "r14", "r15", 0 };
  static char *poola64[] = { "x9", "x10", "x11", "x12", "x13", "x14", "x15", "x0", "x1", "x2", "x3", "x4", "x5", "x6", "x7", "x8", "x19", "x20", "x21", "x22", "x23", "x24", "x25", "x26", "x27", "x28", 0 };
  char **pool = x86 ? pool86 : poola64, *scratch = x86 ? "r11" : "x16";
  int used[32];
  char *saved[16];
  struct cl_list *code = cl_l (), *after = cl_l ();
  struct cs_buf ex;
  cs_b_init (&ex);
  cs_b_str (&ex, "multi");
  if (cl_asmx_state == 1) asmx_x86_begin ();
  if (C->target == 2) asmx_a64_begin ();
  npool = 0;
  while (pool[npool]) { used[npool] = 0; npool++; }
  /* the registers the clobbers name are no operand's */
  i = 0;
  while (i < p->ncl) {
    char *c = x86 ? cl_x86_canon (p->cl[i]) : p->cl[i];
    if (!x86 && c[0] == 'w' && cl_all_digits (c + 1)) c = cl_cat ("x", c + 1);
    j = 0;
    while (j < npool) { if (cl_eq (pool[j], c)) used[j] = 1; j++; }
    i++;
  }
  /* the operands' kinds; x86's fixed registers taken first */
  i = 0;
  while (i < nops) {
    int out = i < p->noc;
    char *c = out ? p->oc[i] : p->ic[i - p->noc];
    char *k = cl_constraint_clean (c), *fx = 0;
    reg[i] = 0;
    match[i] = 0 - 1;
    size[i] = cs_ty_size (ops[i]->t);
    if (x86) {
      if (cl_eq (k, "a")) fx = "rax"; else if (cl_eq (k, "b")) fx = "rbx"; else if (cl_eq (k, "c")) fx = "rcx"; else if (cl_eq (k, "d")) fx = "rdx"; else if (cl_eq (k, "S")) fx = "rsi"; else if (cl_eq (k, "D")) fx = "rdi";
    }
    if (cl_eq (k, "rm") || cl_eq (k, "g") || cl_eq (k, "q") || cl_eq (k, "rme") || cl_eq (k, "re") || cl_eq (k, "ri") || cl_eq (k, "rmi")) k = "r";
    /* (an operand that is a register variable, register unsigned long x15 asm ("x15"): in that register, as gcc
       puts it there; the template names it so (SME's load_za: "+r" (x15) and add w15, w15, 1)) */
    if (!fx && cl_eq (k, "r")) {
      struct cs_ex *v = cl_strip (ops[i]);
      while (v->k == E_ICE || v->k == E_CAST || v->k == E_PAREN) v = cl_strip (cl_k (v, 0));
      if (v->k == E_REF && v->d && v->d->k == DK_VAR && v->d->local && v->d->sp && v->d->sp->asmlabel) {
        char *r = v->d->sp->asmlabel;
        if (!x86 && r[0] == 'w' && cl_all_digits (r + 1)) r = cl_cat ("x", r + 1);
        fx = x86 ? cl_x86_canon (r) : r;
      }
    }
    if (out && (cl_eq (k, "r") || fx)) kind[i] = cl_has_plus (c) ? AM_INOUT : AM_OUT;
    else if (!out && (cl_eq (k, "r") || fx)) kind[i] = AM_IN;
    else if (!out && cl_digit (k[0]) && !k[1] && k[0] - '0' < p->noc) { kind[i] = AM_MATCH; match[i] = k[0] - '0'; }
    else if (cl_eq (k, "m")) kind[i] = AM_MEM;
    else if (!out && (cl_eq (k, "n") || cl_eq (k, "i"))) {
      long long v;
      if (!cl_int_const (ops[i], &v)) cl_fail ("an asm operand n that is no constant", c);
      kind[i] = AM_CONST;
      cval[i] = v;
    }
    else cl_fail ("the asm constraint", c);
    if (size[i] != 1 && size[i] != 2 && size[i] != 4 && size[i] != 8 && kind[i] != AM_MEM && kind[i] != AM_CONST) cl_fail ("an asm operand of that size", c);
    if (fx) {
      reg[i] = fx;
      j = 0;
      while (j < npool) { if (cl_eq (pool[j], fx)) { if (used[j]) cl_fail ("the asm constraint", c); used[j] = 1; } j++; }
    }
    cs_b_byte (&ex, '_');
    cs_b_str (&ex, cl_num (size[i]));
    i++;
  }
  /* the others in turn */
  i = 0;
  while (i < nops) {
    if (!reg[i] && kind[i] != AM_MATCH && kind[i] != AM_CONST) {
      j = 0;
      while (j < npool && used[j]) j++;
      if (j == npool) cl_fail ("an asm statement with too many operands", 0);
      used[j] = 1;
      reg[i] = pool[j];
    }
    i++;
  }
  i = 0;
  while (i < nops) { if (kind[i] == AM_MATCH) reg[i] = reg[match[i]]; i++; }
  /* (the scratch register none of the operands has: aarch64's x16, else x17, else an unused one of the pool) */
  {
    static char *sc86[] = { "r11", 0 }, *sca64[] = { "x16", "x17", 0 };
    char **sc = x86 ? sc86 : sca64;
    long q = 0, rq;
    scratch = 0;
    while (sc[q] && !scratch) {
      int taken = 0;
      rq = 0;
      while (rq < nops) { if (reg[rq] && cl_eq (reg[rq], sc[q])) taken = 1; rq++; }
      rq = 0;
      while (rq < p->ncl) { char *c = x86 ? cl_x86_canon (p->cl[rq]) : p->cl[rq]; if (!x86 && c[0] == 'w' && cl_all_digits (c + 1)) c = cl_cat ("x", c + 1); if (cl_eq (c, sc[q])) taken = 1; rq++; }
      if (!taken) scratch = sc[q];
      q++;
    }
    if (!scratch) {
      j = 0;
      while (j < npool && used[j]) j++;
      if (j == npool) cl_fail ("an asm statement with no register left for its own use", 0);
      used[j] = 1;
      scratch = pool[j];
    }
  }
  /* the callee-saved ones it uses, saved */
  j = 0;
  while (j < npool) {
    long q = 0;
    int cs = 0;
    if (x86) { while (cs86[q]) { if (cl_eq (cs86[q], pool[j])) cs = 1; q++; } }
    else if (j >= 16) cs = 1;
    if (cs && used[j]) { saved[ncs] = pool[j]; ncs++; }
    j++;
  }
  /* the arguments: each operand's address, or its value (an input; a matching one into its output's register) */
  i = 0;
  while (i < nops) { argk[i] = 0 - 1; if (kind[i] != AM_CONST) { argk[i] = nargs; nargs++; } i++; }
  if (x86) {
    long s = 0;
    while (s < ncs) { cl_push (code, cl_n1 ("pushq", cl_n (saved[s]))); s++; }
    cl_push (code, cl_n1 ("pushq", cl_n ("r9")));
    cl_push (code, cl_n1 ("pushq", cl_n ("r8")));
    cl_push (code, cl_n1 ("pushq", cl_n ("rcx")));
    cl_push (code, cl_n1 ("pushq", cl_n ("rdx")));
    cl_push (code, cl_n1 ("pushq", cl_n ("rsi")));
    cl_push (code, cl_n1 ("pushq", cl_n ("rdi")));
  } else {
    long s = 0;
    frame = 64 + 8 * ncs;
    if (frame % 16) frame = frame + 8;
    cl_push (code, cl_ins ("subi", cl_num (frame), "sp", "sp"));
    while (s < 8) { cl_push (code, cl_ins ("str", cl_num (8 * s), "sp", cl_cat ("x", cl_num (s)))); s++; }
    s = 0;
    while (s < ncs) { cl_push (code, cl_ins ("str", cl_num (64 + 8 * s), "sp", saved[s])); s++; }
  }
  {
    /* (where argument k is now) */
    long pass = 0;
    while (pass < 3) {
      i = 0;
      while (i < nops) {
        long k = argk[i], at;
        int want = pass == 0 ? (kind[i] == AM_IN || kind[i] == AM_MEM) : pass == 1 ? kind[i] == AM_INOUT : kind[i] == AM_MATCH;
        if (x86) at = k < 6 ? 8 * k : 48 + 8 * ncs + 8 + 8 * (k - 6);
        else at = k < 8 ? 8 * k : frame + 8 * (k - 8);
        if (want) {
          if (x86) cl_push (code, cl_ins ("movq.m", cl_num (at), "rsp", reg[i]));
          else cl_push (code, cl_ins ("ldr", cl_num (at), "sp", reg[i]));
          if (kind[i] == AM_INOUT) {
            long z = size[i];
            if (x86) cl_push (code, cl_ins (z == 8 ? "movq.m" : z == 4 ? "movl.m" : z == 2 ? "movw.m" : "movb.m", "0", reg[i], cl_x86_sub (reg[i], z)));
            else cl_push (code, cl_ins (z == 8 ? "ldr" : z == 4 ? "ldrw" : z == 2 ? "ldrh" : "ldrb", "0", reg[i], cl_a64_sub (reg[i], z)));
          }
        }
        if (pass == 2 && (kind[i] == AM_OUT || kind[i] == AM_INOUT)) {
          long z = size[i];
          if (x86) {
            cl_push (after, cl_ins ("movq.m", cl_num (at), "rsp", scratch));
            cl_push (after, cl_ins (z == 8 ? "movq.mr" : z == 4 ? "movl.mr" : z == 2 ? "movw.mr" : "movb.mr", cl_x86_sub (reg[i], z), "0", scratch));
          } else {
            cl_push (after, cl_ins ("ldr", cl_num (at), "sp", scratch));
            cl_push (after, cl_ins (z == 8 ? "str" : z == 4 ? "strw" : z == 2 ? "strh" : "strb", "0", scratch, cl_a64_sub (reg[i], z)));
          }
        }
        i++;
      }
      pass++;
    }
  }
  /* the template's operands: a register by its operand's size (as gcc names it), a memory one by its address */
  i = 0;
  while (i < nops) {
    long z = size[i];
    if (kind[i] == AM_CONST) text[i] = x86 ? cl_cat ("$", cl_num (cval[i])) : cl_num (cval[i]);
    else if (kind[i] == AM_MEM) text[i] = x86 ? cl_cat3 ("0(%", reg[i], ")") : cl_cat3 ("[", reg[i], "]");
    else if (kind[i] == AM_MATCH) text[i] = text[match[i]];
    else text[i] = x86 ? cl_x86_sub (reg[i], z) : cl_a64_sub (reg[i], z);
    i++;
  }
  {
    struct cs_buf b;
    char *t, *tmpl = p->tmpl;
    long q = 0;
    cs_b_init (&b);
    while (tmpl[q]) {
      if (tmpl[q] == '%' && tmpl[q + 1] == '%') { cs_b_byte (&b, '%'); q += 2; continue; }
      if (tmpl[q] == '%') {
        long m = q + 1, v = 0, ds;
        char mod = 0;
        int named = 0;
        if (tmpl[m] >= 'a' && tmpl[m] <= 'z' && (cl_digit (tmpl[m + 1]) || tmpl[m + 1] == '[')) { mod = tmpl[m]; m++; }
        ds = m;
        if (tmpl[m] == '[') {
          long e = m + 1, z = 0;
          char *nm;
          while (tmpl[e] && tmpl[e] != ']') e++;
          nm = cl_copy ((unsigned char *) tmpl + m + 1, e - m - 1);
          v = 0 - 1;
          while (z < nops) { char *on = z < p->noc ? p->on[z] : p->inm[z - p->noc]; if (on && cl_eq (on, nm)) v = z; z++; }
          if (v < 0 || !tmpl[e]) cl_fail ("the asm operand", tmpl);
          m = e + 1;
          named = 1;
        }
        else while (cl_digit (tmpl[m])) { v = v * 10 + (tmpl[m] - '0'); m++; }
        if (named || m > ds) {
          char *r;
          if (v >= nops) cl_fail ("the asm operand", tmpl);
          r = text[v];
          if (!mod) ;
          else if (kind[v] == AM_CONST && (mod == 'c' || (!x86 && mod == 'n'))) r = cl_num (cval[v]);
          else if (kind[v] == AM_CONST || kind[v] == AM_MEM) cl_fail ("the asm operand of that modifier", tmpl);
          else if (!x86 && (mod == 'w' || mod == 'x')) r = mod == 'w' ? cl_a64_sub (reg[v], 4) : reg[v];
          else if (x86 && (mod == 'q' || mod == 'k' || mod == 'w' || mod == 'b')) r = cl_x86_sub (reg[v], mod == 'q' ? 8 : mod == 'k' ? 4 : mod == 'w' ? 2 : 1);
          else cl_fail ("the asm operand of that modifier", tmpl);
          if (x86 && r[0] != '0' && r[0] != '$' && r[0] != '-' && !cl_digit (r[0])) cs_b_byte (&b, '%');
          cs_b_str (&b, r);
          q = m;
          continue;
        }
      }
      cs_b_byte (&b, tmpl[q]);
      q++;
    }
    t = cl_copy (b.p, b.n);
    q = 0;
    while (t[q]) {
      long e = q, x;
      char *line;
      int empty = 1;
      while (t[e] && t[e] != ';') e++;
      line = cl_copy ((unsigned char *) t + q, e - q);
      x = 0;
      while (line[x]) { if (!cl_space (line[x])) empty = 0; x++; }
      if (!empty) cl_ins_other (line, code);
      q = e;
      if (t[q] == ';') q++;
    }
  }
  cl_append (code, after);
  if (x86) {
    long s = ncs - 1;
    cl_push (code, cl_ins ("addq.i", "48", "rsp", 0));
    while (s >= 0) { cl_push (code, cl_n1 ("popq", cl_n (saved[s]))); s--; }
  } else {
    long s = 0;
    while (s < ncs) { cl_push (code, cl_ins ("ldr", cl_num (64 + 8 * s), "sp", saved[s])); s++; }
    cl_push (code, cl_ins ("addi", cl_num (frame), "sp", "sp"));
  }
  {
    char *name = cl_asm_name (p, cl_copy (ex.p, ex.n));
    struct cl_list *args = cl_l ();
    /* (a name of a long template, xz's range decoder's: its first 80 bytes and a sha of all of it) */
    if (cstrlen (name) > 120) name = cl_asm_sha_name (cl_copy ((unsigned char *) name, 80), name);
    if (!cl_val (&C->asmfn, name)) {
      struct cl_list *d = cl_l ();
      cl_set (&C->asmfn, name);
      /* (F-34 (A), L1: an asm statement's function, its folder's own: two csema runs do not know each other's signatures of one name) */
      if (!T->cxx) cl_push (d, cl_n ("static"));
      cl_push (d, cl_n ("asm"));
      /* (a node holds 255 bytes: a long template is in the name) */
      cl_push (d, cl_n1 ("comment", cl_n (cstrlen (p->tmpl) <= 160 ? cl_cat3 ("the asm statement \"", p->tmpl, "\": its operands' addresses and inputs as arguments") : "an asm statement: its operands' addresses and inputs as arguments")));
      cl_append (d, code);
      cl_push (d, cl_n ("ret"));
      cl_out (cl_nl (cl_cat (name, ":"), d));
    }
    i = 0;
    while (i < nops) {
      if (kind[i] == AM_CONST) ;
      else if (kind[i] == AM_IN || kind[i] == AM_MATCH) cl_push (args, cl_atom (ops[i]));
      else cl_push (args, cl_n1 ("address", cl_atom (ops[i])));
      i++;
    }
    cl_push (o, cl_nl (name, args));
  }
}
/* a want of asm_stmt_other */
enum { AW_VALUE, AW_ADDRESS, AW_MEM, AW_XIN, AW_XOUT, AW_XIO };
struct cl_want { long i; int how; char *r; long j; int hasj; };
static void cl_asm_other (struct cs_st *n, struct cl_list *o)
{
  struct cl_asm p;
  struct cs_ex **ops = n->ops;
  long nops = n->nops, i = 0, nw = 0, ret = 0 - 1, xn = 0, second = 0;
  char **text = alloc ((nops + 1) * sizeof (char *));
  char **xr = alloc ((nops + 1) * sizeof (char *)), *xw = alloc (nops + 1), *narrow = alloc (nops + 1);
  struct cl_want *w = alloc ((nops + 1) * sizeof (struct cl_want));
  struct cl_list *code = cl_l (), *after = cl_l ();
  int blank = 1, x86 = C->target == 1;
  char *tmpl;
  long nreg = cl_nargreg ();
  long argi[128];
  int arghow[128];
  long maxarg = 0 - 1;
  long scratch_at = 0;
  char *scratch[2];
  cl_asm_ops (n, &p);
  tmpl = p.tmpl;
  i = 0;
  while (tmpl[i]) { if (!cl_space (tmpl[i])) blank = 0; i++; }
  /* an empty template whose outputs are all read and written changes nothing */
  if (blank && p.noc) {
    int all = 1;
    i = 0;
    while (i < p.noc) {
      char *c = p.oc[i];
      long q = 0;
      if (!cl_has_plus (c)) all = 0;
      while (c[q] == '=' || c[q] == '+' || c[q] == '&') q++;
      if (!c[q]) all = 0;
      while (c[q]) { if (c[q] != 'r' && c[q] != 'x' && !(C->target == 2 && c[q] == 'w')) all = 0; q++; }
      i++;
    }
    if (all) return;
  }
  /* x86_64's barrier of a double or a float, asm ("" : "=x" (y) : "0" (x)) (math_opt_barrier's): y = x, as the
     x87's "=t" (one register, the value unchanged) */
  if (x86 && blank && p.noc == 1 && p.nic == 1 && nops == 2 && cl_eq (cl_constraint_clean (p.oc[0]), "x") && !cl_has_plus (p.oc[0]) && cl_eq (p.ic[0], "0")) {
    struct cl_list *in = cl_l ();
    cl_push (in, cl_atom (ops[1]));
    if (!cl_eq (cl_tword (ops[0]), cl_tword (ops[1]))) { struct node *c = cl_cast_node (cl_ct (ops[0]->t), in); in = cl_l (); cl_push (in, c); }
    cl_itemx (ops[0], o);
    cl_push (o, cl_n ("="));
    cl_append (o, in);
    return;
  }
  if ((x86 || (C->target == 2 && nops)) && blank && !p.noc) {
    int all = 1;
    i = 0;
    while (i < nops) { if (!cl_pure (ops[i]) || (!x86 && !cl_eq (cl_tword (ops[i]), "long double"))) all = 0; i++; }
    /* (on x86_64 what an input computes in floating point stays, its value unused: its flags are what it is there for) */
    if (all) {
      i = 0;
      while (x86 && i < nops) {
        if (cl_fp_computes (ops[i])) { struct cl_list *v = cl_l (); cl_expr (ops[i], v); cl_push (o, cl_cast_w ("void", v)); }
        i++;
      }
      return;
    }
    /* an empty one whose inputs are all the x87's ("f": math_force_eval of a value with effects, its x87 branch):
       each loaded on its stack (fld of its format), then popped, as gcc does */
    i = 0;
    all = x86;
    while (all && i < nops) { if (!cl_eq (cl_constraint_clean (p.ic[i]), "f")) all = 0; i++; }
    if (all) { cl_x87_in (n, &p, o); return; }
  }
  if (x86) {
    i = 0;
    while (i < p.noc) {
      char *c = p.oc[i];
      long q = 0;
      while (c[q] == '=' || c[q] == '&') q++;
      if (c[q] == 't' && !c[q + 1]) { cl_x87 (n, &p, o); return; }
      i++;
    }
  }
  if (cl_asm_multi_needed (&p)) { cl_asm_multi (n, &p, o); return; }
  cl_asm_size = 0;
  if (x86 && p.noc) {
    long f = 0 - 1;
    i = 0;
    while (i < p.noc && f < 0) {
      char *k = cl_constraint_clean (p.oc[i]);
      if (cl_eq (k, "r") || cl_eq (k, "rm") || cl_eq (k, "q")) f = i;
      i++;
    }
    if (f >= 0) {
      struct cl_list *tw = cl_ct (ops[f]->t);
      char *t = cl_join (tw);
      if (cl_eq (t, "long") || cl_eq (t, "u64") || cl_eq (t, "i64") || cl_is (tw->v[0], "address")) { if (tw->n == 1 || cl_is (tw->v[0], "address")) cl_asm_size = "q"; }
      else if (cl_eq (t, "int") || cl_eq (t, "u32") || cl_eq (t, "i32")) cl_asm_size = "l";
    }
  }
  i = 0;
  while (i < nops) {
    int out = i < p.noc;
    char *c = out ? p.oc[i] : p.ic[i - p.noc];
    char *k = cl_constraint_clean (c);
    char *fx = 0;
    if (x86) {
      struct cs_buf b;
      long q = 0;
      cs_b_init (&b);
      while (k[q]) { if (k[q] != '%') cs_b_byte (&b, k[q]); q++; }
      k = cl_copy (b.p, b.n);
      if (cl_eq (k, "rm") || cl_eq (k, "g") || cl_eq (k, "rme") || cl_eq (k, "re") || cl_eq (k, "rmi") || cl_eq (k, "ri")) k = "r";
      if (cl_eq (k, "a")) fx = "rax"; else if (cl_eq (k, "b")) fx = "rbx"; else if (cl_eq (k, "d")) fx = "rdx"; else if (cl_eq (k, "c")) fx = "rcx"; else if (cl_eq (k, "S")) fx = "rsi"; else if (cl_eq (k, "D")) fx = "rdi";
    }
    /* (g, any general operand, a register as on x86_64: the tests' asm ("" : "=g" (r) : "0" (r)), test-strcmp's) */
    else if (cl_eq (k, "g")) k = "r";
    w[nw].i = i;
    w[nw].r = 0;
    w[nw].hasj = 0;
    if (x86 && !blank && (cl_eq (k, "x") || cl_eq (k, "xm") || (cl_digit (k[0]) && !k[1] && !out && xr[k[0] - '0']))) {
      char *tw = cl_tword (ops[i]);
      if (!cl_eq (tw, "float") && !cl_eq (tw, "double")) cl_fail ("the asm operand of a", tw);
      if (cl_digit (k[0])) { xr[i] = xr[k[0] - '0']; xw[i] = xw[k[0] - '0']; }
      else { xr[i] = cl_cat ("xmm", cl_num (xn)); xn++; xw[i] = cl_eq (tw, "float") ? 's' : 'd'; }
      text[i] = xr[i];
      w[nw].how = cl_has_plus (c) ? AW_XIO : out ? AW_XOUT : AW_XIN;
      nw++;
      i++;
      continue;
    }
    if (out && fx) {
      char *t16 = cl_join (cl_ct (ops[i]->t));
      if (cl_has_plus (c)) cl_fail ("the asm constraint", c);
      w[nw].how = AW_ADDRESS;
      nw++;
      text[i] = fx;
      /* (in the template a 16-bit one is its register's 16 bits, %ax, as gcc writes it) */
      if (cl_eq (t16, "u16") || cl_eq (t16, "short") || cl_eq (t16, "i16")) narrow[i] = 1;
    } else if (out && (cl_eq (k, "r") || (x86 && cl_eq (k, "x")))) {
      if (ret >= 0 && x86 && !cl_has_plus (c) && !second) {
        second = 1;
        w[nw].how = AW_ADDRESS;
        nw++;
        text[i] = "r11";
        i++;
        continue;
      }
      if (ret >= 0) cl_fail ("an asm statement with two register outputs", 0);
      ret = i;
      text[i] = cl_retreg ();
      if (cl_has_plus (c)) { w[nw].how = AW_VALUE; w[nw].r = cl_retreg (); nw++; }
    } else if (!out && cl_digit (k[0]) && !k[1]) {
      char *r = text[k[0] - '0'];
      if (!r) cl_fail ("the asm constraint", c);
      w[nw].how = AW_VALUE;
      w[nw].r = r;
      nw++;
    } else if (!out && fx) {
      w[nw].how = AW_VALUE;
      w[nw].r = fx;
      nw++;
      text[i] = fx;
    } else if (!out && (cl_eq (k, "r") || (x86 && cl_eq (k, "x")))) {
      w[nw].how = AW_VALUE;
      nw++;
    } else if (!out && cl_eq (k, "w") && C->target == 2) {
      w[nw].how = AW_VALUE;
      w[nw].r = "w";
      nw++;
    } else if (cl_eq (k, "m")) {
      w[nw].how = AW_MEM;
      nw++;
    } else cl_fail ("the asm constraint", c);
    i++;
  }
  /* the arguments: one that goes to a register that is an argument's is that argument; the others in turn */
  {
    int taken[128];
    long q = 0, nxt = 0, fpn = 0;
    while (q < 128) { taken[q] = 0; argi[q] = 0 - 1; q++; }
    q = 0;
    while (q < nw) {
      if (w[q].r) {
        long s = 0;
        while (s < nreg) { if (cl_eq (cl_argreg (s), w[q].r)) { if (!taken[s]) { w[q].j = s; w[q].hasj = 1; taken[s] = 1; } break; } s++; }
      }
      q++;
    }
    q = 0;
    while (q < nw) {
      if (!w[q].hasj && !(C->target == 2 && w[q].r && cl_eq (w[q].r, "w"))) {
        while (taken[nxt]) nxt++;
        w[q].j = nxt;
        w[q].hasj = 1;
        taken[nxt] = 1;
        nxt++;
      }
      q++;
    }
    q = 0;
    while (q < nw) { if (!w[q].hasj) { w[q].j = 100 + fpn; w[q].hasj = 1; fpn++; } q++; }
    q = 0;
    while (q < nw) { if (w[q].j >= nreg && w[q].j < 100) cl_fail ("an asm statement with too many operands", 0); q++; }
    if (fpn > 8) cl_fail ("an asm statement with too many operands", 0);
  }
  if (second) { scratch[0] = "r10"; scratch[1] = 0; } else { scratch[0] = "r10"; scratch[1] = "r11"; }
  {
    long pos = 0;
    while (pos < 128) {
      long q = 0;
      while (q < nw) {
        if (w[q].j == pos) {
          long ix = w[q].i;
          char *r = w[q].r, *a = 0;
          int how = w[q].how;
          if (pos < 100) a = cl_argreg (pos);
          argi[pos] = ix;
          arghow[pos] = how == AW_VALUE;
          if (pos > maxarg) maxarg = pos;
          if (how == AW_XIN || how == AW_XOUT || how == AW_XIO) {
            char *sfx = xw[ix] == 's' ? "s" : "d";
            if (how == AW_XIN || how == AW_XIO) { struct node *m = cl_n (cl_cat3 ("movs", sfx, ".n.m0")); nd_add (m, cl_n ("0")); nd_add (m, cl_n (a)); nd_add (m, cl_n (xr[ix])); cl_push (code, m); }
            if (how != AW_XIN) { struct node *m = cl_n (cl_cat3 ("movs", sfx, ".n.m0r")); nd_add (m, cl_n (xr[ix])); nd_add (m, cl_n ("0")); nd_add (m, cl_n (a)); cl_push (after, m); }
          } else if (how == AW_ADDRESS) {
            struct cl_list *tw = cl_ct (ops[ix]->t);
            char *t = cl_join (tw), *sz = 0;
            long v = 0;
            int inuse = 0;
            if (!x86) cl_fail ("the asm output of that target", p.oc[ix]);
            if (cl_eq (t, "int") || cl_eq (t, "u32") || cl_eq (t, "i32")) sz = "l";
            else if (cl_eq (t, "long") || cl_eq (t, "u64") || cl_eq (t, "i64") || cl_ends (t, " address") || cl_ends (t, " pointer") || cl_eq (t, "address") || cl_eq (t, "pointer")) sz = "q";
            else if (cl_eq (t, "u16") || cl_eq (t, "short") || cl_eq (t, "i16")) sz = "w";
            else cl_fail ("the asm output of a", t);
            while (v < nops) { if (text[v] && cl_eq (text[v], a)) inuse = 1; v++; }
            if (inuse) {
              char *kk = scratch_at < 2 ? scratch[scratch_at] : 0;
              struct node *m;
              if (!kk) cl_fail ("an asm statement with too many outputs", 0);
              scratch_at++;
              m = cl_n ("movq");
              nd_add (m, cl_n (a));
              nd_add (m, cl_n (kk));
              cl_unshift1 (code, m);
              a = kk;
            }
            {
              struct node *m = cl_n (cl_cat3 ("mov", sz, ".mr"));
              nd_add (m, cl_n (text[ix]));
              nd_add (m, cl_n ("0"));
              nd_add (m, cl_n (a));
              cl_push (after, m);
            }
          } else if (how == AW_MEM) {
            if (x86) text[ix] = cl_cat3 ("0(%", a, ")");
            else text[ix] = cl_cat3 ("[", a, "]");
          } else if (r && cl_eq (r, "w")) {
            char *tw = cl_tword (ops[ix]), *pp;
            long fk = pos - 100, vv = 16 + fk;
            struct node *m;
            if (!cl_eq (tw, "float") && !cl_eq (tw, "double")) cl_fail ("the asm operand w of a", tw);
            pp = cs_pick (cl_eq (tw, "float"), "s", "d");
            m = cl_n (cl_cat ("fmov.", pp));
            nd_add (m, cl_n (cl_cat (pp, cl_num (fk))));
            nd_add (m, cl_n (cl_cat (pp, cl_num (vv))));
            cl_push (code, m);
            text[ix] = cl_cat (pp, cl_num (vv));
          } else if (r && !cl_eq (r, a)) {
            if (C->target == 2) { struct node *m = cl_n ("orr"); nd_add (m, cl_n (a)); nd_add (m, cl_n ("xzr")); nd_add (m, cl_n (r)); cl_push (code, m); }
            else { struct node *m = cl_n ("movq"); nd_add (m, cl_n (a)); nd_add (m, cl_n (r)); cl_push (code, m); }
          } else if (!text[ix]) text[ix] = a;
        }
        q++;
      }
      pos++;
    }
  }
  {
    /* the template: x86's %v, gcc's dialects, its operands, %% */
    struct cs_buf b;
    char *t, *t2;
    long j = 0;
    cs_b_init (&b);
    while (tmpl[j]) {
      if (tmpl[j] == '%' && tmpl[j + 1] == 'v') { j += 2; continue; }
      cs_b_byte (&b, tmpl[j]);
      j++;
    }
    t = cl_copy (b.p, b.n);
    cs_b_init (&b);
    j = 0;
    while (t[j]) {
      if (t[j] == '{') {
        long e = j + 1, bar = 0 - 1;
        while (t[e] && t[e] != '}') { if (t[e] == '|' && bar < 0) bar = e; e++; }
        if (t[e] == '}') {
          long stop = bar >= 0 ? bar : e, q = j + 1;
          while (q < stop) { cs_b_byte (&b, t[q]); q++; }
          j = e + 1;
          continue;
        }
      }
      cs_b_byte (&b, t[j]);
      j++;
    }
    t = cl_copy (b.p, b.n);
    cs_b_init (&b);
    j = 0;
    while (t[j]) {
      if (t[j] == '%') {
        long m = j + 1, v = 0, ds;
        char mod = 0;
        if (t[m] >= 'a' && t[m] <= 'z') { mod = t[m]; m++; }
        ds = m;
        while (cl_digit (t[m])) { v = v * 10 + (t[m] - '0'); m++; }
        if (m > ds) {
          char *r;
          if (v >= nops || !text[v]) cl_fail ("the asm operand", t);
          r = text[v];
          if (x86 && !mod && narrow[v] && r[0] == 'r' && r[1] && r[2] == 'x' && !r[3]) r = r + 1;
          else if (x86 && !mod && narrow[v] && (cl_eq (r, "rsi") || cl_eq (r, "rdi"))) r = r + 1;
          if (mod == 'w' && r[0] == 'x' && cl_all_digits (r + 1)) r = cl_cat ("w", r + 1);
          else if (mod && !(x86 && mod == 'd' && r[0] == 'x' && r[1] == 'm') && !(mod == 's' && r[0] == 's' && cl_digit (r[1])) && !(mod == 'd' && r[0] == 'd' && cl_digit (r[1])) && !(mod == 'x' && r[0] == 'x' && cl_digit (r[1]))) cl_fail ("the asm operand of that modifier", t);
          if (x86) {
            long q = 0;
            int paren = 0;
            while (r[q]) { if (r[q] == '(') paren = 1; q++; }
            if (!paren) cs_b_byte (&b, '%');
          }
          cs_b_str (&b, r);
          j = m;
          continue;
        }
      }
      cs_b_byte (&b, t[j]);
      j++;
    }
    t2 = cl_copy (b.p, b.n);
    cs_b_init (&b);
    j = 0;
    while (t2[j]) { if (t2[j] == '%' && t2[j + 1] == '%') j++; cs_b_byte (&b, t2[j]); j++; }
    t = cl_copy (b.p, b.n);
    j = 0;
    while (t[j]) {
      long e = j, x;
      char *line;
      int empty = 1;
      while (t[e] && t[e] != ';') e++;
      line = cl_copy ((unsigned char *) t + j, e - j);
      x = 0;
      while (line[x]) { if (!cl_space (line[x])) empty = 0; x++; }
      if (!empty) cl_ins_other (line, code);
      j = e;
      if (t[j] == ';') j++;
    }
    cl_append (code, after);
  }
  {
    char *name = cl_asm_name (&p, 0);
    struct cl_list *args = cl_l ();
    struct node *cnode;
    long j = 0, last = maxarg < 99 ? maxarg : 0 - 1;
    if (!cl_val (&C->asmfn, name)) {
      struct cl_list *d = cl_l ();
      cl_set (&C->asmfn, name);
      /* (F-34 (A), L1: an asm statement's function, its folder's own: two csema runs do not know each other's signatures of one name) */
      if (!T->cxx) cl_push (d, cl_n ("static"));
      cl_push (d, cl_n ("asm"));
      cl_push (d, cl_n1 ("comment", cl_n (cl_cat3 ("glibc's asm statement \"", tmpl, "\""))));
      cl_asm_keep (code);
      cl_append (d, code);
      cl_push (d, cl_n ("ret"));
      cl_out (cl_nl (cl_cat (name, ":"), d));
    }
    if (maxarg >= 100) {
      /* (the last below 100) */
      last = 0 - 1;
      j = 0;
      while (j < 100) { if (argi[j] >= 0) last = j; j++; }
    }
    j = 0;
    while (j < 128) {
      if (argi[j] >= 0) {
        if (arghow[j]) cl_push (args, cl_atom (ops[argi[j]]));
        else cl_push (args, cl_n1 ("address", cl_atom (ops[argi[j]])));
      } else if (j <= last) cl_push (args, cl_n ("0"));
      j++;
    }
    cnode = cl_nl (name, args);
    if (ret >= 0) { cl_itemx (ops[ret], o); cl_push (o, cl_n ("=")); }
    cl_push (o, cnode);
  }
}
/* arm's: register variables rname0 (or a1), a2 a3 a4 v1 v2 v3 the arguments, r7 the number, the asm swi 0x0 */
static long cl_arm_argno (char *r)
{
  if (cl_eq (r, "r0") || cl_eq (r, "a1")) return 0;
  if (cl_eq (r, "r1") || cl_eq (r, "a2")) return 1;
  if (cl_eq (r, "r2") || cl_eq (r, "a3")) return 2;
  if (cl_eq (r, "r3") || cl_eq (r, "a4")) return 3;
  if (cl_eq (r, "r4") || cl_eq (r, "v1")) return 4;
  if (cl_eq (r, "r5") || cl_eq (r, "v2")) return 5;
  if (cl_eq (r, "r6") || cl_eq (r, "v3")) return 6;
  return 0 - 1;
}
static void cl_syscall_arm (struct cs_st *cs, struct cl_list *o, int *found)
{
  struct cs_st *as = 0;
  struct cl_asm p;
  struct cl_map regof, reg, locals;
  long i = 0;
  regof.tab = 0; regof.count = 0; reg.tab = 0; reg.count = 0; locals.tab = 0; locals.count = 0;
  while (i < cs->nk) { if (cs->kid[i]->k == S_ASM) { as = cs->kid[i]; break; } i++; }
  if (!as) return;
  cl_asm_ops (as, &p);
  {
    char *t = p.tmpl;
    while (cl_space (*t)) t++;
    if (!cl_starts (t, "swi") || !cl_space (t[3])) return;
    t = t + 3;
    while (cl_space (*t)) t++;
    if (!cl_starts (t, "0x0") || cl_alpha (t[3]) || cl_digit (t[3])) return;
  }
  if (p.noc != 1 || !cl_eq (p.oc[0], "=r")) return;
  i = 0;
  while (i < cs->nk) {
    struct cs_st *s = cs->kid[i];
    if (s->k == S_DECL) {
      struct cs_dl *x = s->dl;
      while (x) {
        struct cs_decl *v = x->d;
        if (x->kind == 0 && v) {
          if (v->sp && v->sp->asmlabel) { cl_put (&regof, cl_dn (v), v->sp->asmlabel); if (v->init) cl_put (&reg, v->sp->asmlabel, v->init); }
          else if (v->init && v->name) cl_put (&locals, cl_dn (v), v->init);
        }
        x = x->nxt;
      }
    }
    i++;
  }
  i = 0;
  while (i < cs->nk) {
    struct cs_st *s = cs->kid[i];
    if (s->k == S_EXPR && s->e->k == E_BIN && cl_name_is (s->e, "=")) {
      struct cs_ex *l = cl_strip (cl_k (s->e, 0));
      if (l->k == E_REF && cl_has (&regof, cl_dn (l->d))) cl_put (&reg, cl_get (&regof, cl_dn (l->d)), cl_k (s->e, 1));
    }
    i++;
  }
  if (!cl_has (&reg, "r7")) cl_fail ("a syscall without its number", 0);
  {
    struct cl_list *x = cl_l ();
    struct cs_ex *byno[8];
    long a = 0;
    static char *rn[] = { "r0", "a1", "r1", "a2", "r2", "a3", "r3", "a4", "r4", "v1", "r5", "v2", "r6", "v3", 0 };
    while (a < 8) { byno[a] = 0; a++; }
    a = 0;
    while (rn[a]) { struct cs_ex *e = cl_get (&reg, rn[a]); if (e) byno[cl_arm_argno (rn[a])] = e; a++; }
    cl_itemx (cl_p (cl_get (&reg, "r7")), x);
    a = 0;
    while (a <= 6) {
      struct cs_ex *e = byno[a], *s;
      if (!e) break;
      e = cl_p (e);
      s = cl_strip (e);
      if (s->k == E_REF && cl_has (&locals, cl_dn (s->d))) e = cl_p (cl_get (&locals, cl_dn (s->d)));
      cl_itemx (e, x);
      a++;
    }
    cl_push (o, cl_nl ("syscall", x));
    *found = 1;
  }
}
/* x86_64's: register variables rdi rsi rdx r10 r8 r9 = the arguments, the asm syscall with the number in the output's place */
static void cl_syscall_x86 (struct cs_st *cs, struct cl_list *o, int *found)
{
  struct cs_st *as = 0;
  struct cl_asm p;
  struct cl_map reg, locals;
  long i = 0, nother = 0, num = 0 - 1;
  struct cs_st *other = 0;
  struct cs_ex **ops;
  reg.tab = 0; reg.count = 0; locals.tab = 0; locals.count = 0;
  while (i < cs->nk) { if (cs->kid[i]->k == S_ASM) { as = cs->kid[i]; break; } i++; }
  if (!as) return;
  cl_asm_ops (as, &p);
  ops = as->ops;
  {
    /* /^\s*syscall[\s;]*$/ */
    char *t = p.tmpl;
    while (cl_space (*t)) t++;
    if (!cl_starts (t, "syscall")) return;
    t = t + 7;
    while (cl_space (*t) || *t == ';') t++;
    if (*t) return;
  }
  if (p.noc != 1 || !cl_eq (p.oc[0], "=a")) return;
  i = 0;
  while (i < cs->nk) { if (cs->kid[i]->k != S_DECL && cs->kid[i]->k != S_ASM) { if (!other) other = cs->kid[i]; nother++; } i++; }
  {
    struct cs_ex *oute = cl_strip (ops[0]);
    struct cs_ex *last = other && other->k == S_EXPR ? cl_strip (cl_p (other->e)) : 0;
    while (last && (last->k == E_CAST || last->k == E_PAREN)) last = cl_strip (cl_k (last, 0));
    if (nother > 1) return;
    if (nother && (other != cs->kid[cs->nk - 1] || !last || last->k != E_REF || oute->k != E_REF || last->d != oute->d)) return;
  }
  i = 0;
  while (i < p.nic) { if (cl_eq (p.ic[i], "0")) { num = i; break; } i++; }
  if (num < 0) cl_fail ("a syscall without its number", 0);
  i = 0;
  while (i < cs->nk) {
    struct cs_st *s = cs->kid[i];
    if (s->k == S_DECL) {
      struct cs_dl *x = s->dl;
      while (x) {
        struct cs_decl *v = x->d;
        if (x->kind == 0 && v && v->init) {
          if (v->sp && v->sp->asmlabel) {
            char *nm = cl_dn (v);
            static char *rr[] = { "rdi", "rsi", "rdx", "r10", "r8", "r9" };
            if (nm[0] == '_' && nm[1] == 'a' && nm[2] >= '1' && nm[2] <= '6' && !nm[3]) cl_put (&reg, rr[nm[2] - '1'], v->init);
          } else if (v->name) cl_put (&locals, cl_dn (v), v->init);
        }
        x = x->nxt;
      }
    }
    i++;
  }
  i = 0;
  while (i < p.nic) {
    char *c = p.ic[i];
    char *r = 0;
    if (cl_eq (c, "D")) r = "rdi"; else if (cl_eq (c, "S")) r = "rsi"; else if (cl_eq (c, "d")) r = "rdx";
    if (r) cl_put_new (&reg, r, ops[p.noc + i]);
    i++;
  }
  {
    struct cl_list *x = cl_l ();
    static char *argr[] = { "rdi", "rsi", "rdx", "r10", "r8", "r9", 0 };
    long a = 0;
    cl_itemx (ops[p.noc + num], x);
    while (argr[a]) {
      struct cs_ex *e = cl_get (&reg, argr[a]), *s;
      if (!e) break;
      e = cl_p (e);
      s = cl_strip (e);
      if (s->k == E_REF && cl_has (&locals, cl_dn (s->d))) e = cl_p (cl_get (&locals, cl_dn (s->d)));
      cl_itemx (e, x);
      a++;
    }
    cl_push (o, cl_nl ("syscall", x));
    *found = 1;
  }
}
