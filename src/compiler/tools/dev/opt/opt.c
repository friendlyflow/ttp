/* Copyright (C) 2026 Nico Verrijdt
   This file is part of ttp. It is free software: you can redistribute it
   and/or modify it under the terms of the GNU General Public License as
   published by the Free Software Foundation, version 3 of the License.
   It comes with no warranty. See the file LICENSE for the full text.  */

/* opt.c: dev source of tools/ffopt.ff, the optimiser of ttpc -O2 (lane S5).
   ttpc -O2 --optimiser PATH runs it as a child: ttpc records the code of a
   function's body as its C layer makes it (gen/patches/s5rec.pl, s5win.pl),
   sends the records on ffopt's stdin, and makes the code of the records
   ffopt answers on its stdout, in their order.

   A message: its length in bytes (a word), then its records; each record
   is a multiple of 8 bytes, its words 8 bytes, the low byte first:

     1  a primitive of the C layer: 1, its name (ttpc's pointer), its count,
        its 3 numbers, its string (ttpc's pointer, 0 if none), the name's
        length, the string's length + 1 (0 if none); then the name and the
        string, each with a NUL and NULs to a multiple of 8
     4  the same, its first number the number of a label (its address there)
     2  a label: 2, its number
     3  a row of -g's lines: 3, its node, its bit 0, the C place (2 words)
     5  bytes of the code as they are: 5, their count, them, NULs to 8
     6  bytes skipped: 6, their count
     7  (answers only) an instruction or a macro of the target: 7, the name
        (a hint, 0 here), its count of operands (up to 6), 6 operands, their
        tags (byte i: 0 a number, 1 a label's number, 2 a string of that
        length), the name's length; the name, then each string, each with a
        NUL and NULs to 8
     8  (requests only) facts: 8, then 4 words: 1 (2 where the body starts),
        the C layer's depth below FP, the epilogue's label, targ_abi + 256
        with -g + 512 where frames are recorded + 1024 for a void function;
        3, a local's depth below FP, its size, 0; 4, the body's end, the
        cleanups the code past it calls (se_top: their locals' addresses
        taken there)

   A message that is a whole body (2 ... 4) on any target, made only of the
   primitives below, is optimised (on arm, where a word is 32 bits, values
   folded as 32 bits, a system call's arguments loaded into r0..r6 and its
   number into r7, the callee-saved r4..r7 saved as colours are; the C layer's
   64-bit pairs, the `_p` primitives, as two words each: loads, stores,
   pushes, logic and tests by word, add, sub, ++, negation and the
   compares through the carry and the flags, a compare and its branch one,
   the divisions as -O's twins, udiv where both high words are 0, the
   rest passed through): the stack machine's V, L and X, its pushed slots and the
   locals become variables, the variables webs (the C layer's &&
   and || jumps threaded on to where they end), then copy and constant
   propagation, folding, the same operation again as a copy (in a block
   and the blocks it falls into), what is known of upper bits and 0/1
   values (in a block, and of a whole web: what all its defs make), an
   extension to 64 bits whose upper bits nothing reads as a copy, sums and
   shifts reassociated (the constant last, into a load's offset), compare
   and branch (on x86_64 and arm with an immediate where every def of b is
   one constant), dead code, constants and addresses (FP's, a global's) of a
   loop defined before it (a global's not out of a loop that calls, nor kept
   past a call: made again after it, but on arm), a global's load at its
   address in one (x86_64 movq.p / movl.p, its stores mov*.pr, its address
   leaq.p into any register; riscv64 the shared page's cc_ldg_X), on aarch64 a shift into the operand of an add,
   sub, and, orr or eor and a load at a base and an index, on x86_64 a
   shift by 1..3 into an add (lea), an add into a load's address (base,
   index scaled, displacement) and a load into the operation or compare
   that is its only use (the memory its operand), on arm A32's rotated
   immediates and its saves in one stmdb/ldmdb (lr ffopt's scratch), and graph
   colouring (Chaitin-Briggs with iterated coalescing, Appel's; constants
   and FP's addresses rematerialised; such a value live across a call and
   read only outside loops made again before each read) onto the target's registers (the
   callee-saved ones it takes kept on the frame's top, the C layer's frame
   moved below them); then jumps (to jumps, over jumps, to the next, a jump
   to code nothing else reaches replaced by that code), loops with their
   test at the bottom too, and the target's own instructions, a branch
   short where a measure of the code bounds its label within reach (its
   own labels are never ttpc's: their branches are the bytes to them, a
   number, where all between has a size known exactly). Anything else is
   answered as it came (the code without -O2). Run as ffopt-check (its
   name ends in -check), it verifies the IR and the allocation of each
   function it optimises, and stops at a fault; run as ffopt-id, it
   answers every message as it came (make check-O2: the plain build's
   bytes, the recorder and the answers' replay proved). */

/* the runtime: tools/rt.ff's alloc, tools/c.ff's cp_*, the page's own op_read (opt/shim.ff.txt; the dev build's shim.c) */
/* (its sizes the host's word; ffopt's own numbers are long long, 64 bits on every host: built for arm, it answers as on the others) */
void *alloc (long n);
long cp_write (int fd, unsigned char *p, long n);
void cp_exit (int status);
long op_read (long fd, unsigned char *buf, long n);

static long long slen (char *s) { long long n = 0; while (s[n]) n++; return n; }
static int streq (char *p, char *q) { while (*p && *p == *q) { p++; q++; } return *p == *q; }
static void stop (char *m)
{
  cp_write (2, (unsigned char *) "ffopt: ", 7);
  cp_write (2, (unsigned char *) m, slen (m));
  cp_write (2, (unsigned char *) "\n", 1);
  cp_exit (1);
}

/* ---- words, low byte first */
static long long rd_word (unsigned char *p)
{
  unsigned long long w = 0;
  long long i = 7;
  while (i >= 0) { w = (w << 8) | p[i]; i--; }
  return (long long) w;
}
static void put_word (unsigned char *p, long long v)
{
  unsigned long long w = (unsigned long long) v;
  long long i = 0;
  while (i < 8) { p[i] = (unsigned char) (w & 255); w = w >> 8; i++; }
}
static long long pad8 (long long n) { return (n + 7) & ~7LL; }

/* ---- room that grows (alloc has no free: the old room stays, the new one is twice the need) */
static void *grow (void *p, long long *cap, long long want, long long el)
{
  long long n, i;
  unsigned char *q, *o;
  if (want <= *cap) return p;
  n = 2 * want + 64;
  q = alloc (n * el);
  o = p;
  i = 0;
  while (i < *cap * el) { q[i] = o[i]; i++; }
  *cap = n;
  return q;
}
static void zero (void *p, long long n) { unsigned char *q = p; long long i = 0; while (i < n) { q[i] = 0; i++; } }

/* ---- the records */
struct rec {
  long long kind;
  long long w[8];             /* the words after the kind */
  unsigned char *bytes;  /* the name and the string (1, 4), or the bytes (5), in the message read */
  long long nbytes;           /* their room there */
};
static struct rec **recs;
static long long nrec, rooms;
static struct rec *add_rec (void)
{
  if (nrec == rooms) {
    long long n = rooms ? 2 * rooms : 1024, i = 0;
    struct rec **r = alloc (n * (long long) sizeof (struct rec *));
    while (i < nrec) { r[i] = recs[i]; i++; }
    while (i < n) { r[i] = alloc ((long long) sizeof (struct rec)); i++; }
    recs = r; rooms = n;
  }
  return recs[nrec++];
}
static long long nwords (long long kind)
{
  if (kind == 1 || kind == 4) return 8;
  if (kind == 2 || kind == 6 || kind == 5) return 1;
  if (kind == 3 || kind == 8) return 4;
  return -1;
}
static long long room_of (struct rec *r)
{
  if (r->kind == 1 || r->kind == 4) return pad8 (r->w[6] + 1) + (r->w[7] ? pad8 (r->w[7]) : 0);
  if (r->kind == 5) return pad8 (r->w[0]);
  return 0;
}
static void parse (unsigned char *m, long long n)
{
  long long at = 0;
  nrec = 0;
  while (at < n) {
    struct rec *r = add_rec ();
    long long k, i = 0;
    if (n - at < 8) stop ("a record cut short");
    r->kind = rd_word (m + at);
    k = nwords (r->kind);
    if (k < 0) stop ("a record of an unknown kind");
    at += 8;
    if (n - at < 8 * k) stop ("a record cut short");
    while (i < k) { r->w[i] = rd_word (m + at); at += 8; i++; }
    if ((r->kind == 1 || r->kind == 4) && (r->w[6] < 0 || r->w[6] > 255 || r->w[7] < 0 || r->w[7] > 65536))
      stop ("a primitive's name or string of a length out of range");
    if (r->kind == 5 && (r->w[0] < 0 || r->w[0] > 1048576)) stop ("bytes of a count out of range");
    r->nbytes = room_of (r);
    if (n - at < r->nbytes) stop ("a record cut short");
    r->bytes = m + at;
    if ((r->kind == 1 || r->kind == 4) && (r->bytes[r->w[6]] != 0 || (r->w[7] && r->bytes[pad8 (r->w[6] + 1) + r->w[7] - 1] != 0)))
      stop ("a primitive's name or string without its NUL");
    at += r->nbytes;
  }
}
static char *rname (struct rec *r) { return (char *) r->bytes; }
static char *rstr (struct rec *r) { return r->w[7] ? (char *) r->bytes + pad8 (r->w[6] + 1) : 0; }

/* ---- the answer */
static unsigned char *ob;
static long long ocap, olen;
static void oword (long long v) { ob = grow (ob, &ocap, olen + 8, 1); put_word (ob + olen, v); olen += 8; }
static void obytes (unsigned char *p, long long n) { long long i = 0; ob = grow (ob, &ocap, olen + n, 1); while (i < n) { ob[olen + i] = p[i]; i++; } olen += n; }
static int cur_abi = 4;   /* the target: targ_abi (arm 1, aarch64 2, x86_64 3, riscv64 4) */
#ifndef GPOL
#define GPOL 28   /* M2 2: the targets (1 << targ_abi) where a global's address is made again after a call (never kept in a
                     callee-saved register for it) and not taken out of a loop that calls: riscv64, x86_64, aarch64 (arm: worse) */
#endif
#define GKILL (GPOL & (1 << cur_abi))
#define GLOOP (GPOL & (1 << cur_abi))
static int WB = 8, WLD = 8, word32;   /* a word's bytes, the sub of its load (arm: 4, 12: ldr); word32: values of 32 bits (arm) */
/* measuring (emit_rv's first run): no answer, only the most bytes of each part (mpos) */
static int measuring;
static long long mpos, minexact;
#define MBIG (1LL << 24)
static long long msize (char *name, int rec);
static int mexact (char *name);
static void mlabel (long long n);
static void out_rec (struct rec *r)
{
  long long k = nwords (r->kind), j = 0;
  if (r->kind == 8) return;
  if (measuring) {
    if (r->kind == 1 || r->kind == 4) mpos += msize (rname (r), 1);
    else if (r->kind == 5 || r->kind == 6) mpos += r->w[0];
    else if (r->kind == 2) mlabel (r->w[0]);
    /* (arm: a branch's size never its distance; bytes and skips the counts the pass emits: exact) */
    if (r->kind != 2 && r->kind != 3 && !((r->kind == 1 || r->kind == 4) && mexact (rname (r))) && !(cur_abi == 1 && (r->kind == 5 || r->kind == 6))) minexact++;
    return;
  }
  oword (r->kind);
  while (j < k) { oword (r->w[j]); j++; }
  obytes (r->bytes, r->nbytes);
}
/* kind 7: name, n operands, iop/itag (0 a number, 1 a label's number) */
static long long iop[6], itag[6];
static long long opos;       /* x86_64: the bytes out_ins answered so far (of the instruction's own branches: the bytes before the jump) */
static long long msize (char *name, int rec);
static void out_ins (char *name, long long n)
{
  long long l = slen (name), i = 0, tags = 0;
  if (measuring) { mpos += msize (name, 0); if (streq (name, "cc_li_big")) minexact++; return; }
  if (cur_abi == 3 || cur_abi == 1) opos += msize (name, 0);
  oword (7); oword (0); oword (n);
  while (i < 6) { oword (i < n ? iop[i] : 0); if (i < n) tags |= itag[i] << (8 * i); i++; }
  oword (tags); oword (l);
  obytes ((unsigned char *) name, l + 1);
  i = l + 1;
  while (i & 7) { ob = grow (ob, &ocap, olen + 1, 1); ob[olen++] = 0; i++; }
}
static void ins0 (char *name) { out_ins (name, 0); }
static void ins2 (char *name, long long a, long long b) { iop[0] = a; iop[1] = b; itag[0] = itag[1] = 0; out_ins (name, 2); }
static void ins3 (char *name, long long a, long long b, long long c) { iop[0] = a; iop[1] = b; iop[2] = c; itag[0] = itag[1] = itag[2] = 0; out_ins (name, 3); }
static void out_label (long long n) { if (measuring) mlabel (n); else if (n >= 0) { oword (2); oword (n); } }

/* ---- the target (riscv64, aarch64, x86_64, arm): registers by their numbers */
#define NPH 64              /* register numbers below are the target's, from here on virtual */
#define VBASE NPH
static int R_V, R_L, R_X, R_FP, R_SP, R_ZERO, R_SCR, R_SYSNO, R_RES2;
static long long CALLER, CALLEE, ALLOCM;   /* masks of registers */
static long long SYSCLOB;                  /* what a system call clobbers besides V (x86_64: rcx, r11) */
static int argreg[8], nargreg, sysreg[8];
static int corder[40], ncorder;       /* the colours in the order tried */
static int slot;                      /* bytes of a push */
static void use_tables (int abi);
static int setup_target (int abi, int callee_ok)
{
  int i;
  if (abi != cur_abi && (abi == 4 || abi == 2 || abi == 3 || abi == 1)) {
    cur_abi = abi; use_tables (abi);
  }
  WB = abi == 1 ? 4 : 8; WLD = abi == 1 ? 12 : 8; word32 = abi == 1;
  if (abi == 1) {   /* arm (A32): V r0, L r12, X lr, FP r11, sp 13; lr ffopt's scratch too (never a colour: X only at barriers); no zero
                       register (32 a number of its own); values of 32 bits (word32), a word 4 bytes */
    R_V = 0; R_L = 12; R_X = 14; R_FP = 11; R_SP = 13; R_ZERO = 32; R_SCR = 14; slot = 4; SYSCLOB = 0;
    i = 0; while (i < 8) { argreg[i] = i < 4 ? i : -1; sysreg[i] = i < 7 ? i : -1; i++; }
    nargreg = 4; R_SYSNO = 7; R_RES2 = 1;
    /* caller-saved: r0-r3, r12, lr; callee-saved: r4-r10 */
    CALLER = 0xfLL | (1LL << 12) | (1LL << 14); CALLEE = 0x7fLL << 4;
    ncorder = 0;
    corder[ncorder++] = 1; corder[ncorder++] = 2; corder[ncorder++] = 3; corder[ncorder++] = 12; corder[ncorder++] = 0;
    if (callee_ok) { i = 4; while (i <= 10) corder[ncorder++] = i++; }
    ALLOCM = 0; i = 0; while (i < ncorder) { ALLOCM |= 1LL << corder[i]; i++; }
    return 1;
  }
  if (abi == 2) {   /* aarch64: V x0, L x9, X x10, FP x29; x15 ffopt's scratch; sp a number of its own (31 is xzr here) */
    R_V = 0; R_L = 9; R_X = 10; R_FP = 29; R_SP = 32; R_ZERO = 31; R_SCR = 15; slot = 16; SYSCLOB = 0;
    i = 0; while (i < 8) { argreg[i] = i; sysreg[i] = i; i++; }
    nargreg = 8; R_SYSNO = 8; R_RES2 = 1;
    CALLER = 0x3ffffLL | (1LL << 30); CALLEE = 0x3ffLL << 19;
    ncorder = 0;
    corder[ncorder++] = 11; corder[ncorder++] = 12; corder[ncorder++] = 13; corder[ncorder++] = 14;
    corder[ncorder++] = 9; corder[ncorder++] = 10;
    i = 8; while (i >= 0) corder[ncorder++] = i--;
    if (callee_ok) { i = 19; while (i <= 28) corder[ncorder++] = i++; }
    ALLOCM = 0; i = 0; while (i < ncorder) { ALLOCM |= 1LL << corder[i]; i++; }
    return 1;
  }
  if (abi == 3) {   /* x86_64: V rax, L r10, X r11, FP rbp; no zero register (32 a number of its own), no scratch: shifts take
                       rcx, divisions rax and rdx (clobbered, uses_defs) */
    static int xa[6] = { 7, 6, 2, 1, 8, 9 }, xs[6] = { 7, 6, 2, 10, 8, 9 };
    R_V = 0; R_L = 10; R_X = 11; R_FP = 5; R_SP = 4; R_ZERO = 32; R_SCR = -1; slot = 8;
    i = 0; while (i < 6) { argreg[i] = xa[i]; sysreg[i] = xs[i]; i++; }
    nargreg = 6; R_SYSNO = 0; R_RES2 = 2; SYSCLOB = (1LL << 1) | (1LL << 11);
    /* caller-saved: rax rcx rdx rsi rdi r8-r11; callee-saved: rbx r12-r15 */
    CALLER = 0xfc7LL; CALLEE = (1LL << 3) | (0xfLL << 12);
    ncorder = 0;
    corder[ncorder++] = 6; corder[ncorder++] = 7; corder[ncorder++] = 8; corder[ncorder++] = 9;
    corder[ncorder++] = 10; corder[ncorder++] = 11; corder[ncorder++] = 1; corder[ncorder++] = 2; corder[ncorder++] = 0;
    if (callee_ok) { corder[ncorder++] = 3; i = 12; while (i <= 15) corder[ncorder++] = i++; }
    ALLOCM = 0; i = 0; while (i < ncorder) { ALLOCM |= 1LL << corder[i]; i++; }
    return 1;
  }
  if (abi != 4) return 0;
  R_V = 10; R_L = 5; R_X = 6; R_FP = 8; R_SP = 2; R_ZERO = 0; R_SCR = 31; slot = 8; SYSCLOB = 0;
  i = 0; while (i < 8) { argreg[i] = 10 + i; sysreg[i] = 10 + i; i++; }
  nargreg = 8; R_SYSNO = 17; R_RES2 = 11;
  /* caller-saved: ra t0-t2 a0-a7 t3-t6; callee-saved: s1 s2-s11 */
  CALLER = (1LL << 1) | (1LL << 5) | (1LL << 6) | (1LL << 7) | (0xffLL << 10) | (0xfLL << 28);
  CALLEE = (1LL << 9) | (0x3ffLL << 18);
  ncorder = 0;
  corder[ncorder++] = 7; corder[ncorder++] = 28; corder[ncorder++] = 29; corder[ncorder++] = 30;
  corder[ncorder++] = 5; corder[ncorder++] = 6;
  i = 17; while (i >= 10) corder[ncorder++] = i--;
  if (callee_ok) { corder[ncorder++] = 9; i = 18; while (i <= 27) corder[ncorder++] = i++; }
  ALLOCM = 0; i = 0; while (i < ncorder) { ALLOCM |= 1LL << corder[i]; i++; }
  return 1;
}

/* ---- the primitives taken */
enum {
  P_NONE, P_LI, P_SPFP, P_PUSH, P_POP, P_DROP, P_ADDFP, P_ADDFPL, P_LOAD, P_STORE, P_LDFP, P_STFP,
  P_BIN, P_ADDX, P_MULX, P_MULXL, P_PTRDIFF, P_UN, P_UW, P_UWL, P_SWAP, P_JZ, P_JNZ, P_JMP,
  P_PARAM, P_CALL, P_GLOBAL, P_TEXT, P_RVLD, P_ARG, P_SYSARG, P_SYSCALL, P_ZERO,
  P_SAVEX, P_PUSHL, P_ROOM, P_SRET, P_LDW, P_GETREG, P_VH8, P_RST8, P_STSP,
  /* arm's pairs (a 64-bit value: V r0:r1, its high word VVH; L r12:lr, VL:VX), word32 only: */
  P_PUSHP, P_POPP, P_LOADP, P_STOREP, P_PARAMP, P_EXTP, P_LOGP, P_JZP, P_JNZP,
  P_ARITHP, P_ADDXP, P_CMPP, P_NEGP, P_INVP, P_BOOLP, P_SWAPP, P_LIP
};
/* the operations of O_BIN, O_BINI and the branches' conditions */
enum {
  B_ADD, B_SUB, B_MUL, B_DIV, B_DIVU, B_REM, B_REMU, B_AND, B_OR, B_XOR, B_SHL, B_SHR, B_SAR,
  B_EQ, B_NE, B_LT, B_LTU, B_GT, B_GTU, B_LE, B_LEU, B_GE, B_GEU, NB
};
enum { U_NEG, U_INV, U_BOOL, U_NOT, U_I8, U_I16, U_I32, U_U8, U_U16, U_U32 };
/* loads and stores: their bytes, + 8 where the load is signed */
struct pinfo { char *name; int code, sub; };
static struct pinfo ptab[] = {
  { "cc_li_pos", P_LI, 0 }, { "cc_li_neg", P_LI, 0 }, { "cc_li_big", P_LI, 2 }, { "cc_li_pos32", P_LI, 1 }, { "cc_li_neg32", P_LI, 1 },
  { "cc_push_p", P_PUSHP, 0 }, { "cc_pop_p", P_POPP, 0 }, { "cc_load_p", P_LOADP, 0 }, { "cc_store_p", P_STOREP, 0 },
  { "cc_param_p", P_PARAMP, 0 }, { "cc_ext_p", P_EXTP, 0 }, { "cc_ext_pu", P_EXTP, 1 }, { "cc_ext_lp", P_EXTP, 2 },
  { "cc_ext_lpu", P_EXTP, 3 }, { "cc_and_p", P_LOGP, B_AND }, { "cc_or_p", P_LOGP, B_OR }, { "cc_xor_p", P_LOGP, B_XOR },
  { "cc_jz_p", P_JZP, 0 }, { "cc_jnz_p", P_JNZP, 0 },
  { "cc_add_p", P_ARITHP, B_ADD }, { "cc_sub_p", P_ARITHP, B_SUB }, { "cc_addx_p", P_ADDXP, 0 },
  { "cc_eq_p", P_CMPP, B_EQ }, { "cc_ne_p", P_CMPP, B_NE }, { "cc_lt_p", P_CMPP, B_LT }, { "cc_ltu_p", P_CMPP, B_LTU },
  { "cc_gt_p", P_CMPP, B_GT }, { "cc_gtu_p", P_CMPP, B_GTU }, { "cc_le_p", P_CMPP, B_LE }, { "cc_leu_p", P_CMPP, B_LEU },
  { "cc_ge_p", P_CMPP, B_GE }, { "cc_geu_p", P_CMPP, B_GEU }, { "cc_neg_p", P_NEGP, 0 }, { "cc_inv_p", P_INVP, 0 },
  { "cc_bool_p", P_BOOLP, 0 }, { "cc_not_p", P_BOOLP, 1 }, { "cc_swap_p", P_SWAPP, 0 }, { "cc_li_p", P_LIP, 0 },
  { "cc_spfp", P_SPFP, 0 }, { "cc_push", P_PUSH, 0 }, { "cc_pop", P_POP, 0 }, { "cc_drop", P_DROP, 0 },
  { "cc_addfp", P_ADDFP, 0 }, { "cc_addfp_l", P_ADDFPL, 0 },
  { "cc_load_i8", P_LOAD, 9 }, { "cc_load_i16", P_LOAD, 10 }, { "cc_load_i32", P_LOAD, 12 }, { "cc_load_i64", P_LOAD, 8 },
  { "cc_load_u8", P_LOAD, 1 }, { "cc_load_u16", P_LOAD, 2 }, { "cc_load_u32", P_LOAD, 4 }, { "cc_load_u64", P_LOAD, 8 },
  { "cc_store_8", P_STORE, 1 }, { "cc_store_16", P_STORE, 2 }, { "cc_store_32", P_STORE, 4 }, { "cc_store_64", P_STORE, 8 },
  { "cc_ldfp_i8", P_LDFP, 9 }, { "cc_ldfp_i16", P_LDFP, 10 }, { "cc_ldfp_i32", P_LDFP, 12 }, { "cc_ldfp_i64", P_LDFP, 8 },
  { "cc_ldfp_u8", P_LDFP, 1 }, { "cc_ldfp_u16", P_LDFP, 2 }, { "cc_ldfp_u32", P_LDFP, 4 }, { "cc_ldfp_u64", P_LDFP, 8 },
  { "cc_ldfx_i8", P_LDFP, 9 }, { "cc_ldfx_i16", P_LDFP, 10 }, { "cc_ldfx_i32", P_LDFP, 12 }, { "cc_ldfx_i64", P_LDFP, 8 },
  { "cc_ldfx_u8", P_LDFP, 1 }, { "cc_ldfx_u16", P_LDFP, 2 }, { "cc_ldfx_u32", P_LDFP, 4 }, { "cc_ldfx_u64", P_LDFP, 8 },
  { "cc_stfp_8", P_STFP, 1 }, { "cc_stfp_16", P_STFP, 2 }, { "cc_stfp_32", P_STFP, 4 }, { "cc_stfp_64", P_STFP, 8 },
  { "cc_stfx_8", P_STFP, 1 }, { "cc_stfx_16", P_STFP, 2 }, { "cc_stfx_32", P_STFP, 4 }, { "cc_stfx_64", P_STFP, 8 },
  { "cc_add", P_BIN, B_ADD }, { "cc_sub", P_BIN, B_SUB }, { "cc_mul", P_BIN, B_MUL }, { "cc_div", P_BIN, B_DIV },
  { "cc_divu", P_BIN, B_DIVU }, { "cc_rem", P_BIN, B_REM }, { "cc_remu", P_BIN, B_REMU }, { "cc_and", P_BIN, B_AND },
  { "cc_or", P_BIN, B_OR }, { "cc_xor", P_BIN, B_XOR }, { "cc_shl", P_BIN, B_SHL }, { "cc_shr", P_BIN, B_SHR },
  { "cc_sar", P_BIN, B_SAR }, { "cc_eq", P_BIN, B_EQ }, { "cc_ne", P_BIN, B_NE }, { "cc_lt", P_BIN, B_LT },
  { "cc_ltu", P_BIN, B_LTU }, { "cc_gt", P_BIN, B_GT }, { "cc_gtu", P_BIN, B_GTU }, { "cc_le", P_BIN, B_LE },
  { "cc_leu", P_BIN, B_LEU }, { "cc_ge", P_BIN, B_GE }, { "cc_geu", P_BIN, B_GEU },
  { "cc_addx", P_ADDX, 0 }, { "cc_mulx", P_MULX, 0 }, { "cc_mulx_l", P_MULXL, 0 }, { "cc_ptrdiff", P_PTRDIFF, 0 },
  { "cc_neg", P_UN, U_NEG }, { "cc_inv", P_UN, U_INV }, { "cc_bool", P_UN, U_BOOL }, { "cc_not", P_UN, U_NOT },
  { "cc_ext_i8", P_UN, U_I8 }, { "cc_ext_i16", P_UN, U_I16 }, { "cc_ext_i32", P_UN, U_I32 }, { "cc_rv_sext", P_UN, U_I32 },
  { "cc_ext_u8", P_UN, U_U8 }, { "cc_ext_u16", P_UN, U_U16 }, { "cc_ext_u32", P_UN, U_U32 },
  { "cc_uw", P_UW, 0 }, { "cc_uwl", P_UWL, 0 }, { "cc_swap", P_SWAP, 0 },
  { "cc_jz", P_JZ, 0 }, { "cc_jnz", P_JNZ, 0 }, { "cc_jmp", P_JMP, 0 },
  { "cc_param", P_PARAM, 0 }, { "cc_call", P_CALL, 0 }, { "cc_global", P_GLOBAL, 0 }, { "cc_text", P_TEXT, 0 },
  { "cc_rv_ld8", P_RVLD, 8 }, { "cc_rv_ld4", P_RVLD, 12 }, { "cc_rv_ld2", P_RVLD, 10 }, { "cc_rv_ld2u", P_RVLD, 2 },
  { "cc_rv_ld1", P_RVLD, 9 }, { "cc_rv_ld1u", P_RVLD, 1 },
  { "cc_arg", P_ARG, 8 }, { "cc_sysarg", P_SYSARG, 8 }, { "cc_syscall", P_SYSCALL, 0 }, { "cc_zero", P_ZERO, 0 },
  { "cc_rv_savex", P_SAVEX, 0 }, { "cc_rv_pushl", P_PUSHL, 0 }, { "cc_rv_pusha0", P_PUSH, 0 }, { "cc_rv_room", P_ROOM, 0 },
  { "cc_rv_callp", P_CALL, 0 }, { "cc_rv_sret", P_SRET, 0 }, { "cc_rv_ldw", P_LDW, 0 },
  { "cc_getreg", P_GETREG, 0 }, { "cc_rv_vh8", P_VH8, 0 }, { "cc_rv_rst8", P_RST8, 0 },
  { "cc_stsp", P_STSP, 0 }, { "cc_callp", P_CALL, 0 }, { "cc_pushl", P_PUSHL, 0 },   /* (arm's own) */
  { 0, 0, 0 }
};
/* the primitives passed through as they are (barriers): their registers read and written; riscv64's from its macros */
struct gen { char *name; long long reads, writes; };
static struct gen gen_rv[] = {
/* gentab riscv64 { (tools/dev/opt/gentab.pl macros/riscv64 flattened, opt.c) */
  { "cc_v", 0x0LL, 0x400LL },
  { "cc_l", 0x0LL, 0x400LL },
  { "cc_x", 0x0LL, 0x400LL },
  { "cc_slot", 0x0LL, 0x400LL },
  { "cc_word", 0x0LL, 0x400LL },
  { "cc_argoff", 0x0LL, 0x400LL },
  { "cc_entryoff", 0x0LL, 0x400LL },
  { "cc_tls", 0x0LL, 0x400LL },
  { "cc_tlsend", 0x0LL, 0x400LL },
  { "cc_addtls", 0x400LL, 0x400LL },
  { "cc_settls", 0x400LL, 0x0LL },
  { "cc_irel", 0x0LL, 0x400LL },
  { "cc_fixed", 0x0LL, 0x400LL },
  { "cc_addx", 0x440LL, 0x400LL },
  { "cc_mulx", 0x440LL, 0x400LL },
  { "cc_mulx_l", 0x60LL, 0x20LL },
  { "cc_ptrdiff", 0x460LL, 0x400LL },
  { "cc_zero", 0x60LL, 0x60LL },
  { "cc_bool", 0x400LL, 0x400LL },
  { "cc_neg", 0x400LL, 0x400LL },
  { "cc_not", 0x400LL, 0x400LL },
  { "cc_inv", 0x400LL, 0x400LL },
  { "cc_or", 0x420LL, 0x400LL },
  { "cc_xor", 0x420LL, 0x400LL },
  { "cc_andt", 0x60LL, 0x20LL },
  { "cc_and", 0x420LL, 0x400LL },
  { "cc_eq", 0x420LL, 0x400LL },
  { "cc_ne", 0x420LL, 0x400LL },
  { "cc_lt", 0x420LL, 0x400LL },
  { "cc_ltu", 0x420LL, 0x400LL },
  { "cc_gt", 0x420LL, 0x400LL },
  { "cc_gtu", 0x420LL, 0x400LL },
  { "cc_le", 0x420LL, 0x400LL },
  { "cc_leu", 0x420LL, 0x400LL },
  { "cc_ge", 0x420LL, 0x400LL },
  { "cc_geu", 0x420LL, 0x400LL },
  { "cc_shl", 0x420LL, 0x400LL },
  { "cc_sar", 0x420LL, 0x400LL },
  { "cc_shr", 0x420LL, 0x400LL },
  { "cc_add", 0x420LL, 0x400LL },
  { "cc_sub", 0x420LL, 0x400LL },
  { "cc_mul", 0x420LL, 0x400LL },
  { "cc_div", 0x420LL, 0x400LL },
  { "cc_divu", 0x420LL, 0x400LL },
  { "cc_rem", 0x420LL, 0x400LL },
  { "cc_remu", 0x420LL, 0x400LL },
  { "cc_fadd_s", 0x420LL, 0x400LL },
  { "cc_fsub_s", 0x420LL, 0x400LL },
  { "cc_fmul_s", 0x420LL, 0x400LL },
  { "cc_fdiv_s", 0x420LL, 0x400LL },
  { "cc_feq_s", 0x420LL, 0x400LL },
  { "cc_fne_s", 0x420LL, 0x400LL },
  { "cc_flt_s", 0x420LL, 0x400LL },
  { "cc_fgt_s", 0x420LL, 0x400LL },
  { "cc_fle_s", 0x420LL, 0x400LL },
  { "cc_fge_s", 0x420LL, 0x400LL },
  { "cc_fneg_s", 0x400LL, 0x400LL },
  { "cc_cvt_s_l", 0x400LL, 0x400LL },
  { "cc_cvt_l_s", 0x400LL, 0x400LL },
  { "cc_cvt_s_lu", 0x400LL, 0x400LL },
  { "cc_cvt_lu_s", 0x400LL, 0x400LL },
  { "cc_fadd_d", 0x420LL, 0x400LL },
  { "cc_fsub_d", 0x420LL, 0x400LL },
  { "cc_fmul_d", 0x420LL, 0x400LL },
  { "cc_fdiv_d", 0x420LL, 0x400LL },
  { "cc_feq_d", 0x420LL, 0x400LL },
  { "cc_fne_d", 0x420LL, 0x400LL },
  { "cc_flt_d", 0x420LL, 0x400LL },
  { "cc_fgt_d", 0x420LL, 0x400LL },
  { "cc_fle_d", 0x420LL, 0x400LL },
  { "cc_fge_d", 0x420LL, 0x400LL },
  { "cc_fneg_d", 0x400LL, 0x400LL },
  { "cc_cvt_d_l", 0x400LL, 0x400LL },
  { "cc_cvt_l_d", 0x400LL, 0x400LL },
  { "cc_cvt_d_lu", 0x400LL, 0x400LL },
  { "cc_cvt_lu_d", 0x400LL, 0x400LL },
  { "cc_cvt_d_s", 0x400LL, 0x400LL },
  { "cc_cvt_s_d", 0x400LL, 0x400LL },
  { "cc_swap", 0x420LL, 0x460LL },
  { "cc_ext_i8", 0x400LL, 0x400LL },
  { "cc_ext_i16", 0x400LL, 0x400LL },
  { "cc_ext_i32", 0x400LL, 0x400LL },
  { "cc_ext_u8", 0x400LL, 0x400LL },
  { "cc_ext_u16", 0x400LL, 0x400LL },
  { "cc_ext_u32", 0x400LL, 0x400LL },
  { "cc_uw", 0x420LL, 0x420LL },
  { "cc_load_i8", 0x400LL, 0x400LL },
  { "cc_load_i16", 0x400LL, 0x400LL },
  { "cc_load_i32", 0x400LL, 0x400LL },
  { "cc_load_i64", 0x400LL, 0x400LL },
  { "cc_load_u8", 0x400LL, 0x400LL },
  { "cc_load_u16", 0x400LL, 0x400LL },
  { "cc_load_u32", 0x400LL, 0x400LL },
  { "cc_load_u64", 0x400LL, 0x400LL },
  { "cc_store_8", 0x420LL, 0x0LL },
  { "cc_store_16", 0x420LL, 0x0LL },
  { "cc_store_32", 0x420LL, 0x0LL },
  { "cc_store_64", 0x420LL, 0x0LL },
  { "cc_ctreg", 0x0LL, 0x400LL },
  { "cc_abi", 0x0LL, 0x400LL },
  { "cc_rv_resf", 0x0LL, 0x400LL },
  { "cc_rv_resd", 0x0LL, 0x400LL },
  { "cc_rv_resv", 0x80LL, 0x400LL },
  { "cc_rv_pf", 0x0LL, 0x400LL },
  { "cc_rv_pd", 0x0LL, 0x400LL },
  { "cc_rv_retf", 0x400LL, 0x0LL },
  { "cc_rv_retd", 0x400LL, 0x0LL },
  { "cc_rv_retw1", 0x400LL, 0x400LL },
  { "cc_rv_retw2", 0x400LL, 0xc00LL },
  { "cc_rv_sext", 0x400LL, 0x400LL },
  { "cc_rv_va8", 0x400LL, 0x4c0LL },
  { "cc_uwl", 0x20LL, 0x20LL },
  { "cc_ptrd1", 0x420LL, 0x400LL },
  { "cc_load_p", 0x400LL, 0xc00LL },
  { "cc_store_p", 0xc20LL, 0x0LL },
  { "cc_ext_p", 0x400LL, 0x800LL },
  { "cc_ext_pu", 0x0LL, 0x800LL },
  { "cc_ext_lp", 0x20LL, 0x80LL },
  { "cc_ext_lpu", 0x0LL, 0x80LL },
  { "cc_bool_p", 0xc00LL, 0x400LL },
  { "cc_not_p", 0xc00LL, 0x400LL },
  { "cc_neg_p", 0xc00LL, 0x10000c00LL },
  { "cc_inv_p", 0xc00LL, 0xc00LL },
  { "cc_addx_p", 0xc40LL, 0x30000c00LL },
  { "cc_or_p", 0xca0LL, 0xc00LL },
  { "cc_xor_p", 0xca0LL, 0xc00LL },
  { "cc_and_p", 0xca0LL, 0xc00LL },
  { "cc_add_p", 0xca0LL, 0x10000c00LL },
  { "cc_sub_p", 0xca0LL, 0x10000c00LL },
  { "cc_eq_p", 0xca0LL, 0xc00LL },
  { "cc_ne_p", 0xca0LL, 0xc00LL },
  { "cc_lt_p", 0xca0LL, 0x60000400LL },
  { "cc_ltu_p", 0xca0LL, 0x60000400LL },
  { "cc_ge_p", 0xca0LL, 0x60000400LL },
  { "cc_geu_p", 0xca0LL, 0x60000400LL },
  { "cc_gt_p", 0xca0LL, 0x60000400LL },
  { "cc_gtu_p", 0xca0LL, 0x60000400LL },
  { "cc_le_p", 0xca0LL, 0x60000400LL },
  { "cc_leu_p", 0xca0LL, 0x60000400LL },
  { "cc_mul_p", 0xca0LL, 0x10000c80LL },
  { "cc_shl_p", 0x70000ca0LL, 0x70000c00LL },
  { "cc_shr_p", 0x70000ca0LL, 0x70000c00LL },
  { "cc_sar_p", 0x70000ca0LL, 0x70000c00LL },
  { "cc_args2_p", 0xca0LL, 0x3c00LL },
  { "cc_rv_box16", 0x400LL, 0x10000400LL },
  { 0, 0, 0 } /* } gentab */
};
static struct gen gen_a64[] = {
/* gentab aarch64 { (tools/dev/opt/gentab.pl macros/aarch64 flattened, opt.c) */
  { "cc_v", 0x0LL, 0x0LL },
  { "cc_l", 0x0LL, 0x0LL },
  { "cc_x", 0x0LL, 0x0LL },
  { "cc_slot", 0x0LL, 0x0LL },
  { "cc_word", 0x0LL, 0x0LL },
  { "cc_argoff", 0x0LL, 0x0LL },
  { "cc_entryoff", 0x0LL, 0x0LL },
  { "cc_tls", 0x0LL, 0x0LL },
  { "cc_tlsend", 0x0LL, 0x0LL },
  { "cc_addtls", 0x1LL, 0x10001LL },
  { "cc_settls", 0x1LL, 0x10000LL },
  { "cc_irel", 0x0LL, 0x0LL },
  { "cc_fixed", 0x0LL, 0x0LL },
  { "cc_addx", 0x401LL, 0x1LL },
  { "cc_mulx", 0x401LL, 0x1LL },
  { "cc_mulx_l", 0x600LL, 0x200LL },
  { "cc_ptrdiff", 0x601LL, 0x1LL },
  { "cc_zero", 0x600LL, 0x600LL },
  { "cc_bool", 0x1LL, 0x1LL },
  { "cc_neg", 0x1LL, 0x1LL },
  { "cc_not", 0x1LL, 0x1LL },
  { "cc_inv", 0x1LL, 0x1LL },
  { "cc_or", 0x201LL, 0x1LL },
  { "cc_xor", 0x201LL, 0x1LL },
  { "cc_andt", 0x600LL, 0x200LL },
  { "cc_and", 0x201LL, 0x1LL },
  { "cc_eq", 0x201LL, 0x1LL },
  { "cc_ne", 0x201LL, 0x1LL },
  { "cc_lt", 0x201LL, 0x1LL },
  { "cc_ltu", 0x201LL, 0x1LL },
  { "cc_gt", 0x201LL, 0x1LL },
  { "cc_gtu", 0x201LL, 0x1LL },
  { "cc_le", 0x201LL, 0x1LL },
  { "cc_leu", 0x201LL, 0x1LL },
  { "cc_ge", 0x201LL, 0x1LL },
  { "cc_geu", 0x201LL, 0x1LL },
  { "cc_shl", 0x201LL, 0x1LL },
  { "cc_sar", 0x201LL, 0x1LL },
  { "cc_shr", 0x201LL, 0x1LL },
  { "cc_add", 0x201LL, 0x1LL },
  { "cc_sub", 0x201LL, 0x1LL },
  { "cc_mul", 0x201LL, 0x1LL },
  { "cc_div", 0x201LL, 0x1LL },
  { "cc_divu", 0x201LL, 0x1LL },
  { "cc_rem", 0x201LL, 0x10001LL },
  { "cc_remu", 0x201LL, 0x10001LL },
  { "cc_fadd_s", 0x201LL, 0x1LL },
  { "cc_fsub_s", 0x201LL, 0x1LL },
  { "cc_fmul_s", 0x201LL, 0x1LL },
  { "cc_fdiv_s", 0x201LL, 0x1LL },
  { "cc_feq_s", 0x201LL, 0x1LL },
  { "cc_fne_s", 0x201LL, 0x1LL },
  { "cc_flt_s", 0x201LL, 0x1LL },
  { "cc_fgt_s", 0x201LL, 0x1LL },
  { "cc_fle_s", 0x201LL, 0x1LL },
  { "cc_fge_s", 0x201LL, 0x1LL },
  { "cc_fneg_s", 0x1LL, 0x1LL },
  { "cc_cvt_s_l", 0x1LL, 0x1LL },
  { "cc_cvt_l_s", 0x1LL, 0x1LL },
  { "cc_cvt_s_lu", 0x1LL, 0x1LL },
  { "cc_cvt_lu_s", 0x1LL, 0x1LL },
  { "cc_fadd_d", 0x201LL, 0x1LL },
  { "cc_fsub_d", 0x201LL, 0x1LL },
  { "cc_fmul_d", 0x201LL, 0x1LL },
  { "cc_fdiv_d", 0x201LL, 0x1LL },
  { "cc_feq_d", 0x201LL, 0x1LL },
  { "cc_fne_d", 0x201LL, 0x1LL },
  { "cc_flt_d", 0x201LL, 0x1LL },
  { "cc_fgt_d", 0x201LL, 0x1LL },
  { "cc_fle_d", 0x201LL, 0x1LL },
  { "cc_fge_d", 0x201LL, 0x1LL },
  { "cc_fneg_d", 0x1LL, 0x1LL },
  { "cc_cvt_d_l", 0x1LL, 0x1LL },
  { "cc_cvt_l_d", 0x1LL, 0x1LL },
  { "cc_cvt_d_lu", 0x1LL, 0x1LL },
  { "cc_cvt_lu_d", 0x1LL, 0x1LL },
  { "cc_cvt_d_s", 0x1LL, 0x1LL },
  { "cc_cvt_s_d", 0x1LL, 0x1LL },
  { "cc_swap", 0x201LL, 0x10201LL },
  { "cc_ext_i8", 0x1LL, 0x1LL },
  { "cc_ext_i16", 0x1LL, 0x1LL },
  { "cc_ext_i32", 0x1LL, 0x1LL },
  { "cc_ext_u8", 0x1LL, 0x1LL },
  { "cc_ext_u16", 0x1LL, 0x1LL },
  { "cc_ext_u32", 0x1LL, 0x1LL },
  { "cc_uw", 0x201LL, 0x201LL },
  { "cc_load_i8", 0x1LL, 0x1LL },
  { "cc_load_i16", 0x1LL, 0x1LL },
  { "cc_load_i32", 0x1LL, 0x1LL },
  { "cc_load_i64", 0x1LL, 0x1LL },
  { "cc_load_u8", 0x1LL, 0x1LL },
  { "cc_load_u16", 0x1LL, 0x1LL },
  { "cc_load_u32", 0x1LL, 0x1LL },
  { "cc_load_u64", 0x1LL, 0x1LL },
  { "cc_store_8", 0x201LL, 0x0LL },
  { "cc_store_16", 0x201LL, 0x0LL },
  { "cc_store_32", 0x201LL, 0x0LL },
  { "cc_store_64", 0x201LL, 0x0LL },
  { "cc_ctreg", 0x0LL, 0x0LL },
  { "cc_abi", 0x0LL, 0x0LL },
  { "cc_a64_resf", 0x0LL, 0x1LL },
  { "cc_a64_resd", 0x0LL, 0x1LL },
  { "cc_a64_resv", 0x10000LL, 0x1LL },
  { "cc_a64_retf", 0x1LL, 0x0LL },
  { "cc_a64_retd", 0x1LL, 0x0LL },
  { "cc_a64_retq", 0x1LL, 0x0LL },
  { "cc_a64_retw1", 0x1LL, 0x1LL },
  { "cc_a64_retw2", 0x1LL, 0x3LL },
  { "cc_uwl", 0x200LL, 0x200LL },
  { "cc_ptrd1", 0x201LL, 0x1LL },
  { "cc_wadd", 0x201LL, 0x1LL },
  { "cc_wmul", 0x201LL, 0x1LL },
  { "cc_wsub", 0x201LL, 0x1LL },
  { "cc_load_p", 0x1LL, 0x3LL },
  { "cc_store_p", 0x203LL, 0x0LL },
  { "cc_ext_p", 0x1LL, 0x2LL },
  { "cc_ext_pu", 0x0LL, 0x2LL },
  { "cc_ext_lp", 0x200LL, 0x800LL },
  { "cc_ext_lpu", 0x0LL, 0x800LL },
  { "cc_bool_p", 0x3LL, 0x1LL },
  { "cc_not_p", 0x3LL, 0x1LL },
  { "cc_neg_p", 0x3LL, 0x3LL },
  { "cc_inv_p", 0x3LL, 0x3LL },
  { "cc_addx_p", 0x403LL, 0x10003LL },
  { "cc_or_p", 0xa03LL, 0x3LL },
  { "cc_xor_p", 0xa03LL, 0x3LL },
  { "cc_and_p", 0xa03LL, 0x3LL },
  { "cc_add_p", 0xa03LL, 0x3LL },
  { "cc_sub_p", 0xa03LL, 0x3LL },
  { "cc_eq_p", 0xa03LL, 0x3LL },
  { "cc_ne_p", 0xa03LL, 0x3LL },
  { "cc_lt_p", 0xa03LL, 0x1LL },
  { "cc_ltu_p", 0xa03LL, 0x1LL },
  { "cc_ge_p", 0xa03LL, 0x1LL },
  { "cc_geu_p", 0xa03LL, 0x1LL },
  { "cc_gt_p", 0xa03LL, 0x1LL },
  { "cc_gtu_p", 0xa03LL, 0x1LL },
  { "cc_le_p", 0xa03LL, 0x1LL },
  { "cc_leu_p", 0xa03LL, 0x1LL },
  { "cc_mul_p", 0xa03LL, 0x10003LL },
  { "cc_shl_p", 0x30a03LL, 0x30003LL },
  { "cc_shr_p", 0x30a03LL, 0x30003LL },
  { "cc_sar_p", 0x30a03LL, 0x30003LL },
  { "cc_args2_p", 0xa03LL, 0xfLL },
  { "cc_cvt_h_s", 0x1LL, 0x1LL },
  { "cc_cvt_h_d", 0x1LL, 0x1LL },
  { "cc_cvt_s_h", 0x1LL, 0x1LL },
  { "cc_cvt_d_h", 0x1LL, 0x1LL },
  { 0, 0, 0 } /* } gentab */
};
static struct gen gen_x64[] = {
/* gentab x86_64 { (tools/dev/opt/gentab.pl macros/x86_64 flattened, opt.c) */
  { "cc_ptrd1", 0x401LL, 0x1LL },
  { "cc_uwl", 0x400LL, 0x400LL },
  { "cc_wadd", 0x401LL, 0x1LL },
  { "cc_wmul", 0x401LL, 0x1LL },
  { "cc_wsub", 0x401LL, 0x1LL },
  { "cc_v", 0x0LL, 0x0LL },
  { "cc_l", 0x0LL, 0x0LL },
  { "cc_x", 0x0LL, 0x0LL },
  { "cc_slot", 0x0LL, 0x0LL },
  { "cc_word", 0x0LL, 0x0LL },
  { "cc_char", 0x0LL, 0x0LL },
  { "cc_argoff", 0x0LL, 0x0LL },
  { "cc_entryoff", 0x0LL, 0x0LL },
  { "cc_tls", 0x0LL, 0x0LL },
  { "cc_tlsend", 0x0LL, 0x0LL },
  { "cc_irel", 0x0LL, 0x0LL },
  { "cc_fixed", 0x0LL, 0x0LL },
  { "cc_addx", 0x801LL, 0x1LL },
  { "cc_mulx", 0x801LL, 0x1LL },
  { "cc_mulx_l", 0xc00LL, 0x400LL },
  { "cc_bool", 0x1LL, 0x1LL },
  { "cc_neg", 0x1LL, 0x1LL },
  { "cc_not", 0x1LL, 0x1LL },
  { "cc_inv", 0x1LL, 0x1LL },
  { "cc_or", 0x401LL, 0x1LL },
  { "cc_xor", 0x401LL, 0x1LL },
  { "cc_andt", 0xc00LL, 0x400LL },
  { "cc_and", 0x401LL, 0x1LL },
  { "cc_eq", 0x401LL, 0x401LL },
  { "cc_ne", 0x401LL, 0x401LL },
  { "cc_lt", 0x401LL, 0x401LL },
  { "cc_ltu", 0x401LL, 0x401LL },
  { "cc_gt", 0x401LL, 0x401LL },
  { "cc_gtu", 0x401LL, 0x401LL },
  { "cc_le", 0x401LL, 0x401LL },
  { "cc_leu", 0x401LL, 0x401LL },
  { "cc_ge", 0x401LL, 0x401LL },
  { "cc_geu", 0x401LL, 0x401LL },
  { "cc_add", 0x401LL, 0x1LL },
  { "cc_sub", 0x401LL, 0x1LL },
  { "cc_mul", 0x401LL, 0x1LL },
  { "cc_fadd_s", 0x401LL, 0x1LL },
  { "cc_fsub_s", 0x401LL, 0x1LL },
  { "cc_fmul_s", 0x401LL, 0x1LL },
  { "cc_fdiv_s", 0x401LL, 0x1LL },
  { "cc_feq_s", 0xc01LL, 0x801LL },
  { "cc_fne_s", 0xc01LL, 0x801LL },
  { "cc_flt_s", 0x401LL, 0x1LL },
  { "cc_fgt_s", 0x401LL, 0x1LL },
  { "cc_fle_s", 0x401LL, 0x1LL },
  { "cc_fge_s", 0x401LL, 0x1LL },
  { "cc_fneg_s", 0x1LL, 0x1LL },
  { "cc_cvt_s_l", 0x1LL, 0x1LL },
  { "cc_cvt_l_s", 0x1LL, 0x1LL },
  { "cc_fadd_d", 0x401LL, 0x1LL },
  { "cc_fsub_d", 0x401LL, 0x1LL },
  { "cc_fmul_d", 0x401LL, 0x1LL },
  { "cc_fdiv_d", 0x401LL, 0x1LL },
  { "cc_feq_d", 0xc01LL, 0x801LL },
  { "cc_fne_d", 0xc01LL, 0x801LL },
  { "cc_flt_d", 0x401LL, 0x1LL },
  { "cc_fgt_d", 0x401LL, 0x1LL },
  { "cc_fle_d", 0x401LL, 0x1LL },
  { "cc_fge_d", 0x401LL, 0x1LL },
  { "cc_fneg_d", 0x1LL, 0x1LL },
  { "cc_cvt_d_l", 0x1LL, 0x1LL },
  { "cc_cvt_l_d", 0x1LL, 0x1LL },
  { "cc_cvt_d_s", 0x1LL, 0x1LL },
  { "cc_cvt_s_d", 0x1LL, 0x1LL },
  { "cc_swap", 0x401LL, 0x401LL },
  { "cc_ext_i8", 0x1LL, 0x1LL },
  { "cc_ext_i16", 0x1LL, 0x1LL },
  { "cc_ext_i32", 0x1LL, 0x1LL },
  { "cc_ext_u8", 0x1LL, 0x1LL },
  { "cc_ext_u16", 0x1LL, 0x1LL },
  { "cc_ext_u32", 0x1LL, 0x1LL },
  { "cc_uw", 0x401LL, 0x401LL },
  { "cc_load_i8", 0x1LL, 0x1LL },
  { "cc_load_i16", 0x1LL, 0x1LL },
  { "cc_load_i32", 0x1LL, 0x1LL },
  { "cc_load_i64", 0x1LL, 0x1LL },
  { "cc_load_u8", 0x1LL, 0x1LL },
  { "cc_load_u16", 0x1LL, 0x1LL },
  { "cc_load_u32", 0x1LL, 0x1LL },
  { "cc_load_u64", 0x1LL, 0x1LL },
  { "cc_store_8", 0x401LL, 0x0LL },
  { "cc_store_16", 0x401LL, 0x0LL },
  { "cc_store_32", 0x401LL, 0x0LL },
  { "cc_store_64", 0x401LL, 0x0LL },
  { "cc_ctreg", 0x0LL, 0x0LL },
  { "cc_abi", 0x0LL, 0x0LL },
  { "cc_x64_resf", 0x1LL, 0x1LL },
  { "cc_x64_resd", 0x1LL, 0x1LL },
  { "cc_x64_rstq", 0x800LL, 0x0LL },
  { "cc_x64_rstt", 0x800LL, 0x800LL },
  { "cc_x64_rstt2", 0x800LL, 0x800LL },
  { "cc_x64_resv", 0x800LL, 0x1LL },
  { "cc_x64_retf", 0x1LL, 0x0LL },
  { "cc_x64_retd", 0x1LL, 0x0LL },
  { "cc_x64_retq", 0x1LL, 0x0LL },
  { "cc_x64_rett", 0x1LL, 0x1LL },
  { "cc_x64_rett2", 0x1LL, 0x1LL },
  { "cc_x64_retb", 0x1LL, 0x800LL },
  { "cc_load_p", 0x1LL, 0x5LL },
  { "cc_store_p", 0x405LL, 0x0LL },
  { "cc_ext_p", 0x1LL, 0x4LL },
  { "cc_ext_pu", 0x0LL, 0x4LL },
  { "cc_ext_lp", 0x400LL, 0x200LL },
  { "cc_ext_lpu", 0x0LL, 0x200LL },
  { "cc_bool_p", 0x5LL, 0x1LL },
  { "cc_not_p", 0x5LL, 0x1LL },
  { "cc_neg_p", 0x5LL, 0x5LL },
  { "cc_inv_p", 0x5LL, 0x5LL },
  { "cc_addx_p", 0x805LL, 0x7LL },
  { "cc_or_p", 0x605LL, 0x5LL },
  { "cc_xor_p", 0x605LL, 0x5LL },
  { "cc_and_p", 0x605LL, 0x5LL },
  { "cc_add_p", 0x605LL, 0x5LL },
  { "cc_sub_p", 0x605LL, 0x605LL },
  { "cc_eq_p", 0x605LL, 0x5LL },
  { "cc_ne_p", 0x605LL, 0x5LL },
  { "cc_lt_p", 0x605LL, 0x601LL },
  { "cc_ltu_p", 0x605LL, 0x601LL },
  { "cc_ge_p", 0x605LL, 0x601LL },
  { "cc_geu_p", 0x605LL, 0x601LL },
  { "cc_gt_p", 0x605LL, 0x5LL },
  { "cc_gtu_p", 0x605LL, 0x5LL },
  { "cc_le_p", 0x605LL, 0x5LL },
  { "cc_leu_p", 0x605LL, 0x5LL },
  { "cc_mul_p", 0x605LL, 0x605LL },
  { "cc_shl_p", 0x601LL, 0x807LL },
  { "cc_shr_p", 0x601LL, 0x807LL },
  { "cc_sar_p", 0x601LL, 0x807LL },
  { "cc_args2_p", 0x605LL, 0xc6LL },
  { "cc_load_i8_s1", 0x1LL, 0x1LL },
  { "cc_load_i16_s1", 0x1LL, 0x1LL },
  { "cc_load_i32_s1", 0x1LL, 0x1LL },
  { "cc_load_i64_s1", 0x1LL, 0x1LL },
  { "cc_load_u8_s1", 0x1LL, 0x1LL },
  { "cc_load_u16_s1", 0x1LL, 0x1LL },
  { "cc_load_u32_s1", 0x1LL, 0x1LL },
  { "cc_load_u64_s1", 0x1LL, 0x1LL },
  { "cc_store_8_s1", 0x401LL, 0x0LL },
  { "cc_store_16_s1", 0x401LL, 0x0LL },
  { "cc_store_32_s1", 0x401LL, 0x0LL },
  { "cc_store_64_s1", 0x401LL, 0x0LL },
  { 0, 0, 0 } /* } gentab */
};
static struct gen gen_arm[] = {
/* gentab arm { (tools/dev/opt/gentab.pl macros/arm flattened, opt.c) */
  { "cc_v", 0x0LL, 0x0LL },
  { "cc_l", 0x0LL, 0x0LL },
  { "cc_x", 0x0LL, 0x0LL },
  { "cc_slot", 0x0LL, 0x0LL },
  { "cc_word", 0x0LL, 0x0LL },
  { "cc_abi", 0x0LL, 0x0LL },
  { "cc_res_f", 0x0LL, 0x1LL },
  { "cc_ret_f", 0x1LL, 0x0LL },
  { "cc_ret_d", 0x1LL, 0x0LL },
  { "cc_ret_dr", 0x1LL, 0x3LL },
  { "cc_ret_w", 0x1LL, 0x1LL },
  { "cc_res_v", 0x1000LL, 0x1LL },
  { "cc_argoff", 0x0LL, 0x0LL },
  { "cc_entryoff", 0x0LL, 0x0LL },
  { "cc_tls", 0x0LL, 0x0LL },
  { "cc_tlsend", 0x0LL, 0x0LL },
  { "cc_addtls", 0x4001LL, 0x4001LL },
  { "cc_irel", 0x0LL, 0x0LL },
  { "cc_fixed", 0x0LL, 0x0LL },
  { "cc_addx", 0x4001LL, 0x1LL },
  { "cc_mulx", 0x4001LL, 0x1LL },
  { "cc_mulx_l", 0x5000LL, 0x1000LL },
  { "cc_ptrdiff", 0x5001LL, 0x1LL },
  { "cc_bool", 0x1LL, 0x1LL },
  { "cc_neg", 0x1LL, 0x1LL },
  { "cc_not", 0x1LL, 0x1LL },
  { "cc_inv", 0x1LL, 0x1LL },
  { "cc_or", 0x1001LL, 0x1LL },
  { "cc_xor", 0x1001LL, 0x1LL },
  { "cc_andt", 0x5000LL, 0x1000LL },
  { "cc_and", 0x1001LL, 0x1LL },
  { "cc_eq", 0x1001LL, 0x1LL },
  { "cc_ne", 0x1001LL, 0x1LL },
  { "cc_lt", 0x1001LL, 0x1LL },
  { "cc_ltu", 0x1001LL, 0x1LL },
  { "cc_gt", 0x1001LL, 0x1LL },
  { "cc_gtu", 0x1001LL, 0x1LL },
  { "cc_le", 0x1001LL, 0x1LL },
  { "cc_leu", 0x1001LL, 0x1LL },
  { "cc_ge", 0x1001LL, 0x1LL },
  { "cc_geu", 0x1001LL, 0x1LL },
  { "cc_shl", 0x1001LL, 0x1LL },
  { "cc_sar", 0x1001LL, 0x1LL },
  { "cc_shr", 0x1001LL, 0x1LL },
  { "cc_add", 0x1001LL, 0x1LL },
  { "cc_sub", 0x1001LL, 0x1LL },
  { "cc_mul", 0x1001LL, 0x1LL },
  { "cc_div", 0x1001LL, 0x1LL },
  { "cc_divu", 0x1001LL, 0x1LL },
  { "cc_rem", 0x7001LL, 0x4001LL },
  { "cc_remu", 0x7001LL, 0x4001LL },
  { "cc_fadd_s", 0x1001LL, 0x1LL },
  { "cc_fsub_s", 0x1001LL, 0x1LL },
  { "cc_fmul_s", 0x1001LL, 0x1LL },
  { "cc_fdiv_s", 0x1001LL, 0x1LL },
  { "cc_feq_s", 0x1001LL, 0x1LL },
  { "cc_fne_s", 0x1001LL, 0x1LL },
  { "cc_flt_s", 0x1001LL, 0x1LL },
  { "cc_fgt_s", 0x1001LL, 0x1LL },
  { "cc_fle_s", 0x1001LL, 0x1LL },
  { "cc_fge_s", 0x1001LL, 0x1LL },
  { "cc_fneg_s", 0x1LL, 0x1LL },
  { "cc_cvt_s_l", 0x1LL, 0x1LL },
  { "cc_cvt_l_s", 0x1LL, 0x1LL },
  { "cc_cvt_s_lu", 0x1LL, 0x1LL },
  { "cc_cvt_lu_s", 0x1LL, 0x1LL },
  { "cc_swap", 0x1001LL, 0x5001LL },
  { "cc_feq_dm", 0x7001LL, 0x4001LL },
  { "cc_fne_dm", 0x7001LL, 0x4001LL },
  { "cc_flt_dm", 0x7001LL, 0x4001LL },
  { "cc_fgt_dm", 0x7001LL, 0x4001LL },
  { "cc_fle_dm", 0x7001LL, 0x4001LL },
  { "cc_fge_dm", 0x7001LL, 0x4001LL },
  { "cc_cvt_l_dm", 0x6001LL, 0x4001LL },
  { "cc_cvt_lu_dm", 0x6001LL, 0x4001LL },
  { "cc_cvt_s_dm", 0x6001LL, 0x4001LL },
  { "cc_ext_i8", 0x1LL, 0x1LL },
  { "cc_ext_i16", 0x1LL, 0x1LL },
  { "cc_ext_u8", 0x1LL, 0x1LL },
  { "cc_ext_u16", 0x1LL, 0x1LL },
  { "cc_load_i8", 0x1LL, 0x1LL },
  { "cc_load_i16", 0x1LL, 0x1LL },
  { "cc_load_i32", 0x1LL, 0x1LL },
  { "cc_load_i64", 0x1LL, 0x1LL },
  { "cc_load_u8", 0x1LL, 0x1LL },
  { "cc_load_u16", 0x1LL, 0x1LL },
  { "cc_load_u32", 0x1LL, 0x1LL },
  { "cc_load_u64", 0x1LL, 0x1LL },
  { "cc_store_8", 0x1001LL, 0x0LL },
  { "cc_store_16", 0x1001LL, 0x0LL },
  { "cc_store_32", 0x1001LL, 0x0LL },
  { "cc_store_64", 0x1001LL, 0x0LL },
  { "cc_ctreg", 0x0LL, 0x0LL },
  { "cc_load_p", 0x1LL, 0x3LL },
  { "cc_store_p", 0x1003LL, 0x0LL },
  { "cc_ext_p", 0x1LL, 0x2LL },
  { "cc_ext_pu", 0x0LL, 0x2LL },
  { "cc_ext_lp", 0x1000LL, 0x4000LL },
  { "cc_ext_lpu", 0x0LL, 0x4000LL },
  { "cc_bool_p", 0x3LL, 0x1LL },
  { "cc_not_p", 0x3LL, 0x1LL },
  { "cc_neg_p", 0x3LL, 0x3LL },
  { "cc_inv_p", 0x3LL, 0x3LL },
  { "cc_addx_p", 0x4003LL, 0x3LL },
  { "cc_or_p", 0x5003LL, 0x3LL },
  { "cc_xor_p", 0x5003LL, 0x3LL },
  { "cc_and_p", 0x5003LL, 0x3LL },
  { "cc_add_p", 0x5003LL, 0x3LL },
  { "cc_sub_p", 0x5003LL, 0x3LL },
  { "cc_eq_p", 0x5003LL, 0x1LL },
  { "cc_ne_p", 0x5003LL, 0x1LL },
  { "cc_lt_p", 0x5003LL, 0x5LL },
  { "cc_ltu_p", 0x5003LL, 0x1LL },
  { "cc_gt_p", 0x5003LL, 0x5LL },
  { "cc_gtu_p", 0x5003LL, 0x1LL },
  { "cc_le_p", 0x5003LL, 0x5LL },
  { "cc_leu_p", 0x5003LL, 0x1LL },
  { "cc_ge_p", 0x5003LL, 0x5LL },
  { "cc_geu_p", 0x5003LL, 0x1LL },
  { "cc_mul_p", 0x5003LL, 0xfLL },
  { "cc_shl_p", 0x5001LL, 0xfLL },
  { "cc_shr_p", 0x5001LL, 0xfLL },
  { "cc_sar_p", 0x5001LL, 0xfLL },
  { "cc_divu_p", 0x7003LL, 0x400fLL },
  { "cc_remu_p", 0x7003LL, 0x400fLL },
  { "cc_div_p", 0x7003LL, 0x400fLL },
  { "cc_rem_p", 0x7003LL, 0x400fLL },
  { "cc_cvt_s_p", 0x3LL, 0x400dLL },
  { "cc_cvt_p_dm", 0x6001LL, 0x400fLL },
  { "cc_cvt_p_s", 0x1LL, 0xfLL },
  { "cc_cvt_s_pu", 0x3LL, 0x400dLL },
  { "cc_cvt_pu_dm", 0x6001LL, 0x400fLL },
  { "cc_cvt_pu_s", 0x1LL, 0xfLL },
  { "cc_divu_pq", 0x7003LL, 0x400fLL },
  { "cc_remu_pq", 0x7003LL, 0x400fLL },
  { "cc_div_pq", 0x7003LL, 0x400fLL },
  { "cc_rem_pq", 0x7003LL, 0x400fLL },
  { "cc_ptrd1", 0x1001LL, 0x1LL },
  { "cc_swap_p", 0x5003LL, 0x5007LL },
  { 0, 0, 0 } /* } gentab */
};
static struct gen *gen_cur = gen_rv;
/* the macros' most bytes (the distance to a label bounded: a branch in reach is made short, cc_jXX_b) */
struct msz { char *name; long long size; int exact; };
static struct msz size_rv[] = {
/* sizetab riscv64 { (tools/dev/opt/gentab.pl) */
  { "__tls_al0", 4, 1 },
  { "__tls_al1", 4, 1 },
  { "__tls_end", 4, 1 },
  { "__tls_start", 4, 1 },
  { "beqz", 4, 1 },
  { "bgez", 4, 1 },
  { "bgt", 4, 1 },
  { "bgtu", 4, 1 },
  { "bgtz", 4, 1 },
  { "ble", 4, 1 },
  { "bleu", 4, 1 },
  { "blez", 4, 1 },
  { "bltz", 4, 1 },
  { "bnez", 4, 1 },
  { "call", 8, 1 },
  { "cc_abi", 4, 1 },
  { "cc_add", 4, 1 },
  { "cc_add_p", 16, 1 },
  { "cc_addfp", 4, 1 },
  { "cc_addfp_l", 4, 1 },
  { "cc_addpi", 4, 1 },
  { "cc_addreg", 4, 1 },
  { "cc_addsl", 8, 1 },
  { "cc_addtls", 4, 1 },
  { "cc_addx", 4, 1 },
  { "cc_addx_p", 20, 1 },
  { "cc_addxd", 4, 1 },
  { "cc_alfl", 16, 1 },
  { "cc_alloca", 76, 1 },
  { "cc_alpush", 24, 1 },
  { "cc_alsync", 24, 1 },
  { "cc_and", 4, 1 },
  { "cc_and_p", 8, 1 },
  { "cc_andni", 4, 1 },
  { "cc_andpi", 4, 1 },
  { "cc_andt", 4, 1 },
  { "cc_arg", 4, 1 },
  { "cc_argoff", 4, 1 },
  { "cc_argreg", 4, 1 },
  { "cc_args2_p", 16, 1 },
  { "cc_bool", 4, 1 },
  { "cc_bool_p", 8, 1 },
  { "cc_call", 8, 1 },
  { "cc_call_l", 4, 1 },
  { "cc_calll", 4, 1 },
  { "cc_ctargs", 4, 1 },
  { "cc_ctreg", 4, 1 },
  { "cc_cvt_d_l", 8, 1 },
  { "cc_cvt_d_lu", 8, 1 },
  { "cc_cvt_d_s", 12, 1 },
  { "cc_cvt_l_d", 8, 1 },
  { "cc_cvt_l_s", 8, 1 },
  { "cc_cvt_lu_d", 8, 1 },
  { "cc_cvt_lu_s", 8, 1 },
  { "cc_cvt_s_d", 12, 1 },
  { "cc_cvt_s_l", 8, 1 },
  { "cc_cvt_s_lu", 8, 1 },
  { "cc_div", 4, 1 },
  { "cc_divu", 4, 1 },
  { "cc_drop", 4, 1 },
  { "cc_enter", 16, 1 },
  { "cc_enter_va", 48, 1 },
  { "cc_entryoff", 4, 1 },
  { "cc_eq", 8, 1 },
  { "cc_eq_p", 16, 1 },
  { "cc_ext_i16", 8, 1 },
  { "cc_ext_i32", 4, 1 },
  { "cc_ext_i8", 8, 1 },
  { "cc_ext_lp", 4, 1 },
  { "cc_ext_lpu", 4, 1 },
  { "cc_ext_p", 4, 1 },
  { "cc_ext_pu", 4, 1 },
  { "cc_ext_u16", 8, 1 },
  { "cc_ext_u32", 8, 1 },
  { "cc_ext_u8", 4, 1 },
  { "cc_fadd_d", 16, 1 },
  { "cc_fadd_s", 16, 1 },
  { "cc_fdiv_d", 16, 1 },
  { "cc_fdiv_s", 16, 1 },
  { "cc_feq_d", 12, 1 },
  { "cc_feq_s", 12, 1 },
  { "cc_fge_d", 12, 1 },
  { "cc_fge_s", 12, 1 },
  { "cc_fgt_d", 12, 1 },
  { "cc_fgt_s", 12, 1 },
  { "cc_fixed", 4, 1 },
  { "cc_fle_d", 12, 1 },
  { "cc_fle_s", 12, 1 },
  { "cc_flt_d", 12, 1 },
  { "cc_flt_s", 12, 1 },
  { "cc_fmul_d", 16, 1 },
  { "cc_fmul_s", 16, 1 },
  { "cc_fne_d", 16, 1 },
  { "cc_fne_s", 16, 1 },
  { "cc_fneg_d", 12, 1 },
  { "cc_fneg_q", 36, 1 },
  { "cc_fneg_s", 12, 1 },
  { "cc_fpa", 4, 1 },
  { "cc_fromsc", 4, 1 },
  { "cc_fsub_d", 16, 1 },
  { "cc_fsub_s", 16, 1 },
  { "cc_ge", 8, 1 },
  { "cc_ge_p", 28, 1 },
  { "cc_getreg", 4, 1 },
  { "cc_geu", 8, 1 },
  { "cc_geu_p", 28, 1 },
  { "cc_global", 8, 1 },
  { "cc_gt", 4, 1 },
  { "cc_gt_p", 24, 1 },
  { "cc_gtu", 4, 1 },
  { "cc_gtu_p", 24, 1 },
  { "cc_inv", 4, 1 },
  { "cc_inv_p", 8, 1 },
  { "cc_irel", 4, 1 },
  { "cc_jeq", 8, 1 },
  { "cc_jeq_b", 4, 1 },
  { "cc_jeqni", 12, 1 },
  { "cc_jeqni_b", 8, 1 },
  { "cc_jeqpi", 12, 1 },
  { "cc_jeqpi_b", 8, 1 },
  { "cc_jeqr", 8, 1 },
  { "cc_jeqr_b", 4, 1 },
  { "cc_jeqrr", 8, 1 },
  { "cc_jeqrr_b", 4, 1 },
  { "cc_jge", 8, 1 },
  { "cc_jge_b", 4, 1 },
  { "cc_jgeni", 12, 1 },
  { "cc_jgeni_b", 8, 1 },
  { "cc_jgepi", 12, 1 },
  { "cc_jgepi_b", 8, 1 },
  { "cc_jger", 8, 1 },
  { "cc_jger_b", 4, 1 },
  { "cc_jgerr", 8, 1 },
  { "cc_jgerr_b", 4, 1 },
  { "cc_jgeu", 8, 1 },
  { "cc_jgeu_b", 4, 1 },
  { "cc_jgeuni", 12, 1 },
  { "cc_jgeuni_b", 8, 1 },
  { "cc_jgeupi", 12, 1 },
  { "cc_jgeupi_b", 8, 1 },
  { "cc_jgeur", 8, 1 },
  { "cc_jgeur_b", 4, 1 },
  { "cc_jgeurr", 8, 1 },
  { "cc_jgeurr_b", 4, 1 },
  { "cc_jgt", 8, 1 },
  { "cc_jgt_b", 4, 1 },
  { "cc_jgtni", 12, 1 },
  { "cc_jgtni_b", 8, 1 },
  { "cc_jgtpi", 12, 1 },
  { "cc_jgtpi_b", 8, 1 },
  { "cc_jgtr", 8, 1 },
  { "cc_jgtr_b", 4, 1 },
  { "cc_jgtrr", 8, 1 },
  { "cc_jgtrr_b", 4, 1 },
  { "cc_jgtu", 8, 1 },
  { "cc_jgtu_b", 4, 1 },
  { "cc_jgtuni", 12, 1 },
  { "cc_jgtuni_b", 8, 1 },
  { "cc_jgtupi", 12, 1 },
  { "cc_jgtupi_b", 8, 1 },
  { "cc_jgtur", 8, 1 },
  { "cc_jgtur_b", 4, 1 },
  { "cc_jgturr", 8, 1 },
  { "cc_jgturr_b", 4, 1 },
  { "cc_jle", 8, 1 },
  { "cc_jle_b", 4, 1 },
  { "cc_jleni", 12, 1 },
  { "cc_jleni_b", 8, 1 },
  { "cc_jlepi", 12, 1 },
  { "cc_jlepi_b", 8, 1 },
  { "cc_jler", 8, 1 },
  { "cc_jler_b", 4, 1 },
  { "cc_jlerr", 8, 1 },
  { "cc_jlerr_b", 4, 1 },
  { "cc_jleu", 8, 1 },
  { "cc_jleu_b", 4, 1 },
  { "cc_jleuni", 12, 1 },
  { "cc_jleuni_b", 8, 1 },
  { "cc_jleupi", 12, 1 },
  { "cc_jleupi_b", 8, 1 },
  { "cc_jleur", 8, 1 },
  { "cc_jleur_b", 4, 1 },
  { "cc_jleurr", 8, 1 },
  { "cc_jleurr_b", 4, 1 },
  { "cc_jlt", 8, 1 },
  { "cc_jlt_b", 4, 1 },
  { "cc_jltni", 12, 1 },
  { "cc_jltni_b", 8, 1 },
  { "cc_jltpi", 12, 1 },
  { "cc_jltpi_b", 8, 1 },
  { "cc_jltr", 8, 1 },
  { "cc_jltr_b", 4, 1 },
  { "cc_jltrr", 8, 1 },
  { "cc_jltrr_b", 4, 1 },
  { "cc_jltu", 8, 1 },
  { "cc_jltu_b", 4, 1 },
  { "cc_jltuni", 12, 1 },
  { "cc_jltuni_b", 8, 1 },
  { "cc_jltupi", 12, 1 },
  { "cc_jltupi_b", 8, 1 },
  { "cc_jltur", 8, 1 },
  { "cc_jltur_b", 4, 1 },
  { "cc_jlturr", 8, 1 },
  { "cc_jlturr_b", 4, 1 },
  { "cc_jmp", 4, 1 },
  { "cc_jne", 8, 1 },
  { "cc_jne_b", 4, 1 },
  { "cc_jneni", 12, 1 },
  { "cc_jneni_b", 8, 1 },
  { "cc_jnepi", 12, 1 },
  { "cc_jnepi_b", 8, 1 },
  { "cc_jner", 8, 1 },
  { "cc_jner_b", 4, 1 },
  { "cc_jnerr", 8, 1 },
  { "cc_jnerr_b", 4, 1 },
  { "cc_jnz", 8, 1 },
  { "cc_jnz_b", 4, 1 },
  { "cc_jnz_p", 12, 1 },
  { "cc_jnz_p_b", 8, 1 },
  { "cc_jv", 4, 1 },
  { "cc_jz", 8, 1 },
  { "cc_jz_b", 4, 1 },
  { "cc_jz_p", 12, 1 },
  { "cc_jz_p_b", 8, 1 },
  { "cc_l", 4, 1 },
  { "cc_lddx_i16", 4, 1 },
  { "cc_lddx_i32", 4, 1 },
  { "cc_lddx_i64", 4, 1 },
  { "cc_lddx_i8", 4, 1 },
  { "cc_lddx_u16", 4, 1 },
  { "cc_lddx_u32", 4, 1 },
  { "cc_lddx_u64", 4, 1 },
  { "cc_lddx_u8", 4, 1 },
  { "cc_ldfp_i16", 4, 1 },
  { "cc_ldfp_i32", 4, 1 },
  { "cc_ldfp_i64", 4, 1 },
  { "cc_ldfp_i8", 4, 1 },
  { "cc_ldfp_u16", 4, 1 },
  { "cc_ldfp_u32", 4, 1 },
  { "cc_ldfp_u64", 4, 1 },
  { "cc_ldfp_u8", 4, 1 },
  { "cc_ldfx_i16", 12, 1 },
  { "cc_ldfx_i32", 12, 1 },
  { "cc_ldfx_i64", 12, 1 },
  { "cc_ldfx_i8", 12, 1 },
  { "cc_ldfx_u16", 12, 1 },
  { "cc_ldfx_u32", 12, 1 },
  { "cc_ldfx_u64", 12, 1 },
  { "cc_ldfx_u8", 12, 1 },
  { "cc_ldg_i16", 8, 1 },
  { "cc_ldg_i32", 8, 1 },
  { "cc_ldg_i64", 8, 1 },
  { "cc_ldg_i8", 8, 1 },
  { "cc_ldg_u16", 8, 1 },
  { "cc_ldg_u32", 8, 1 },
  { "cc_ldg_u64", 8, 1 },
  { "cc_ldg_u8", 8, 1 },
  { "cc_ldr_i16", 8, 1 },
  { "cc_ldr_i32", 4, 1 },
  { "cc_ldr_i64", 4, 1 },
  { "cc_ldr_i8", 8, 1 },
  { "cc_ldr_u16", 8, 1 },
  { "cc_ldr_u32", 8, 1 },
  { "cc_ldr_u64", 4, 1 },
  { "cc_ldr_u8", 4, 1 },
  { "cc_ldrd_i16", 4, 1 },
  { "cc_ldrd_i32", 4, 1 },
  { "cc_ldrd_i64", 4, 1 },
  { "cc_ldrd_i8", 4, 1 },
  { "cc_ldrd_u16", 4, 1 },
  { "cc_ldrd_u32", 4, 1 },
  { "cc_ldrd_u64", 4, 1 },
  { "cc_ldrd_u8", 4, 1 },
  { "cc_ldrl_i16", 8, 1 },
  { "cc_ldrl_i32", 4, 1 },
  { "cc_ldrl_i64", 4, 1 },
  { "cc_ldrl_i8", 8, 1 },
  { "cc_ldrl_u16", 8, 1 },
  { "cc_ldrl_u32", 8, 1 },
  { "cc_ldrl_u64", 4, 1 },
  { "cc_ldrl_u8", 4, 1 },
  { "cc_ldrm_i16", 4, 1 },
  { "cc_ldrm_i32", 4, 1 },
  { "cc_ldrm_i64", 4, 1 },
  { "cc_ldrm_i8", 4, 1 },
  { "cc_ldrm_u16", 4, 1 },
  { "cc_ldrm_u32", 4, 1 },
  { "cc_ldrm_u64", 4, 1 },
  { "cc_ldrm_u8", 4, 1 },
  { "cc_ldrz_u32", 4, 1 },
  { "cc_le", 8, 1 },
  { "cc_le_p", 28, 1 },
  { "cc_leave", 20, 1 },
  { "cc_leave_va", 20, 1 },
  { "cc_leu", 8, 1 },
  { "cc_leu_p", 28, 1 },
  { "cc_li_big", 20, 1 },
  { "cc_li_neg", 4, 1 },
  { "cc_li_neg32", 8, 1 },
  { "cc_li_pos", 4, 1 },
  { "cc_li_pos32", 8, 1 },
  { "cc_load_i16", 4, 1 },
  { "cc_load_i32", 4, 1 },
  { "cc_load_i64", 4, 1 },
  { "cc_load_i8", 4, 1 },
  { "cc_load_p", 8, 1 },
  { "cc_load_u16", 4, 1 },
  { "cc_load_u32", 4, 1 },
  { "cc_load_u64", 4, 1 },
  { "cc_load_u8", 4, 1 },
  { "cc_lt", 4, 1 },
  { "cc_lt_p", 24, 1 },
  { "cc_ltu", 4, 1 },
  { "cc_ltu_p", 24, 1 },
  { "cc_mul", 4, 1 },
  { "cc_mul_p", 24, 1 },
  { "cc_mulx", 4, 1 },
  { "cc_mulx_l", 4, 1 },
  { "cc_ne", 8, 1 },
  { "cc_ne_p", 16, 1 },
  { "cc_neg", 4, 1 },
  { "cc_neg_p", 16, 1 },
  { "cc_not", 4, 1 },
  { "cc_not_p", 8, 1 },
  { "cc_or", 4, 1 },
  { "cc_or_p", 8, 1 },
  { "cc_orni", 4, 1 },
  { "cc_orpi", 4, 1 },
  { "cc_param", 4, 1 },
  { "cc_pop", 8, 1 },
  { "cc_pop_p", 12, 1 },
  { "cc_ptrd1", 4, 1 },
  { "cc_ptrdiff", 8, 1 },
  { "cc_ptrdp", 20, 1 },
  { "cc_push", 8, 1 },
  { "cc_push_p", 12, 1 },
  { "cc_raddpi", 4, 1 },
  { "cc_raddrr", 4, 1 },
  { "cc_raddxd", 4, 1 },
  { "cc_rem", 4, 1 },
  { "cc_remu", 4, 1 },
  { "cc_rincpi", 4, 1 },
  { "cc_rrest", 4, 1 },
  { "cc_rsave", 4, 1 },
  { "cc_rshliu", 8, 1 },
  { "cc_rushri", 8, 1 },
  { "cc_rv_adr", 4, 1 },
  { "cc_rv_adrg", 4, 1 },
  { "cc_rv_base", 12, 1 },
  { "cc_rv_base5", 12, 1 },
  { "cc_rv_box16", 8, 1 },
  { "cc_rv_callp", 8, 1 },
  { "cc_rv_callpf", 8, 1 },
  { "cc_rv_fwn", 12, 1 },
  { "cc_rv_fwx", 8, 1 },
  { "cc_rv_ld1", 4, 1 },
  { "cc_rv_ld1f", 4, 1 },
  { "cc_rv_ld1u", 4, 1 },
  { "cc_rv_ld1uf", 4, 1 },
  { "cc_rv_ld2", 4, 1 },
  { "cc_rv_ld2f", 4, 1 },
  { "cc_rv_ld2u", 4, 1 },
  { "cc_rv_ld2uf", 4, 1 },
  { "cc_rv_ld4", 4, 1 },
  { "cc_rv_ld4f", 4, 1 },
  { "cc_rv_ld8", 4, 1 },
  { "cc_rv_ld8f", 4, 1 },
  { "cc_rv_ldb", 8, 1 },
  { "cc_rv_ldbf", 8, 1 },
  { "cc_rv_ldbu", 8, 1 },
  { "cc_rv_ldbuf", 8, 1 },
  { "cc_rv_ldd", 4, 1 },
  { "cc_rv_lddf", 4, 1 },
  { "cc_rv_ldfd", 8, 1 },
  { "cc_rv_ldfdf", 8, 1 },
  { "cc_rv_ldfh", 20, 1 },
  { "cc_rv_ldfhf", 20, 1 },
  { "cc_rv_ldfs", 8, 1 },
  { "cc_rv_ldfsf", 8, 1 },
  { "cc_rv_ldh", 8, 1 },
  { "cc_rv_ldhf", 8, 1 },
  { "cc_rv_ldhu", 8, 1 },
  { "cc_rv_ldhuf", 8, 1 },
  { "cc_rv_ldl", 8, 1 },
  { "cc_rv_ldlf", 8, 1 },
  { "cc_rv_lds", 4, 1 },
  { "cc_rv_ldsf", 4, 1 },
  { "cc_rv_ldw", 8, 1 },
  { "cc_rv_ldwf", 8, 1 },
  { "cc_rv_pd", 4, 1 },
  { "cc_rv_pf", 4, 1 },
  { "cc_rv_pusha0", 8, 1 },
  { "cc_rv_pushl", 8, 1 },
  { "cc_rv_resd", 4, 1 },
  { "cc_rv_resf", 4, 1 },
  { "cc_rv_resv", 4, 1 },
  { "cc_rv_retd", 4, 1 },
  { "cc_rv_retf", 4, 1 },
  { "cc_rv_retw1", 4, 1 },
  { "cc_rv_retw2", 8, 1 },
  { "cc_rv_room", 4, 1 },
  { "cc_rv_rst1", 4, 1 },
  { "cc_rv_rst2", 4, 1 },
  { "cc_rv_rst4", 4, 1 },
  { "cc_rv_rst8", 4, 1 },
  { "cc_rv_rstd", 4, 1 },
  { "cc_rv_rsth", 8, 1 },
  { "cc_rv_rsts", 4, 1 },
  { "cc_rv_rtfd", 4, 1 },
  { "cc_rv_rtfh", 16, 1 },
  { "cc_rv_rtfs", 4, 1 },
  { "cc_rv_rtx1", 4, 1 },
  { "cc_rv_rtx1u", 4, 1 },
  { "cc_rv_rtx2", 4, 1 },
  { "cc_rv_rtx2u", 4, 1 },
  { "cc_rv_rtx4", 4, 1 },
  { "cc_rv_rtx8", 4, 1 },
  { "cc_rv_savex", 36, 1 },
  { "cc_rv_sext", 4, 1 },
  { "cc_rv_sret", 4, 1 },
  { "cc_rv_st", 4, 1 },
  { "cc_rv_stadr", 8, 1 },
  { "cc_rv_stadrg", 8, 1 },
  { "cc_rv_stg", 4, 1 },
  { "cc_rv_stkw", 12, 1 },
  { "cc_rv_stkwf", 12, 1 },
  { "cc_rv_stkwg", 12, 1 },
  { "cc_rv_va16", 24, 1 },
  { "cc_rv_va8", 16, 1 },
  { "cc_rv_vfd", 4, 1 },
  { "cc_rv_vfh", 8, 1 },
  { "cc_rv_vfs", 4, 1 },
  { "cc_rv_vh1", 12, 1 },
  { "cc_rv_vh2", 12, 1 },
  { "cc_rv_vh4", 12, 1 },
  { "cc_rv_vh8", 12, 1 },
  { "cc_rzshri", 4, 1 },
  { "cc_sar", 4, 1 },
  { "cc_sar_p", 48, 1 },
  { "cc_sari", 4, 1 },
  { "cc_setreg", 4, 1 },
  { "cc_settls", 4, 1 },
  { "cc_shl", 4, 1 },
  { "cc_shl_p", 48, 1 },
  { "cc_shli", 4, 1 },
  { "cc_shliu", 8, 1 },
  { "cc_shr", 4, 1 },
  { "cc_shr_p", 48, 1 },
  { "cc_shri", 4, 1 },
  { "cc_slot", 4, 1 },
  { "cc_spfp", 4, 1 },
  { "cc_spfpi", 4, 1 },
  { "cc_stfp_16", 4, 1 },
  { "cc_stfp_32", 4, 1 },
  { "cc_stfp_64", 4, 1 },
  { "cc_stfp_8", 4, 1 },
  { "cc_stfx_16", 12, 1 },
  { "cc_stfx_32", 12, 1 },
  { "cc_stfx_64", 12, 1 },
  { "cc_stfx_8", 12, 1 },
  { "cc_store_16", 4, 1 },
  { "cc_store_32", 4, 1 },
  { "cc_store_64", 4, 1 },
  { "cc_store_8", 4, 1 },
  { "cc_store_p", 8, 1 },
  { "cc_str_16", 8, 1 },
  { "cc_str_32", 8, 1 },
  { "cc_str_64", 4, 1 },
  { "cc_str_8", 4, 1 },
  { "cc_sub", 4, 1 },
  { "cc_sub_p", 16, 1 },
  { "cc_subpi", 4, 1 },
  { "cc_subreg", 4, 1 },
  { "cc_swap", 12, 1 },
  { "cc_sysarg", 4, 1 },
  { "cc_syscall", 12, 1 },
  { "cc_text", 12, 1 },
  { "cc_tls", 4, 1 },
  { "cc_tlsend", 4, 1 },
  { "cc_toarg", 4, 1 },
  { "cc_tosc", 4, 1 },
  { "cc_uw", 16, 1 },
  { "cc_uwl", 8, 1 },
  { "cc_v", 4, 1 },
  { "cc_word", 4, 1 },
  { "cc_x", 4, 1 },
  { "cc_xor", 4, 1 },
  { "cc_xor_p", 8, 1 },
  { "cc_xorni", 4, 1 },
  { "cc_xorpi", 4, 1 },
  { "cc_zero", 16, 1 },
  { "csrr", 4, 1 },
  { "elf_base", 4, 1 },
  { "elf_header", 120, 1 },
  { "elf_header_tls", 120, 1 },
  { "from_base", 4, 1 },
  { "hi", 4, 1 },
  { "host_name_len", 4, 1 },
  { "j", 4, 1 },
  { "jitcall", 4, 1 },
  { "jr", 4, 1 },
  { "la", 8, 1 },
  { "ldword", 4, 1 },
  { "li", 4, 1 },
  { "li32", 8, 1 },
  { "lo", 8, 1 },
  { "load_align", 4, 1 },
  { "load_bytes", 4, 1 },
  { "load_count", 20, 1 },
  { "load_header", 56, 1 },
  { "loads", 56, 1 },
  { "mv", 4, 1 },
  { "neg", 4, 1 },
  { "nop", 4, 1 },
  { "pcrel_hi", 8, 1 },
  { "pcrel_lo", 16, 1 },
  { "program_headers", 56, 1 },
  { "ret", 4, 1 },
  { "seqz", 4, 1 },
  { "stack_header", 56, 1 },
  { "tail", 8, 1 },
  { "tls_align", 8, 1 },
  { "tls_header", 56, 1 },
  { "tls_size", 4, 1 },
  { "tprel", 4, 1 },
  { 0, 0, 0 } /* } sizetab */
};
static struct msz size_a64[] = {
/* sizetab aarch64 { (tools/dev/opt/gentab.pl) */
  { "__tls_al0", 4, 1 },
  { "__tls_al1", 4, 1 },
  { "__tls_end", 4, 1 },
  { "__tls_start", 4, 1 },
  { "al", 4, 1 },
  { "asr", 4, 1 },
  { "asrw", 4, 1 },
  { "call", 4, 1 },
  { "cc", 4, 1 },
  { "cc_a64_adr", 4, 1 },
  { "cc_a64_adrg", 4, 1 },
  { "cc_a64_argg", 4, 1 },
  { "cc_a64_base10", 12, 1 },
  { "cc_a64_base17", 12, 1 },
  { "cc_a64_base9", 12, 1 },
  { "cc_a64_callp", 8, 1 },
  { "cc_a64_callpg", 8, 1 },
  { "cc_a64_fwn", 12, 1 },
  { "cc_a64_fwq", 8, 1 },
  { "cc_a64_fwx", 8, 1 },
  { "cc_a64_ldd", 4, 1 },
  { "cc_a64_lddg", 4, 1 },
  { "cc_a64_lddw", 8, 1 },
  { "cc_a64_lddwg", 8, 1 },
  { "cc_a64_ldhw", 8, 1 },
  { "cc_a64_ldhwg", 8, 1 },
  { "cc_a64_ldq", 8, 1 },
  { "cc_a64_ldqg", 8, 1 },
  { "cc_a64_ldqw", 8, 1 },
  { "cc_a64_ldqwg", 8, 1 },
  { "cc_a64_lds", 4, 1 },
  { "cc_a64_ldsg", 4, 1 },
  { "cc_a64_ldsw", 8, 1 },
  { "cc_a64_ldswg", 8, 1 },
  { "cc_a64_ldxw", 8, 1 },
  { "cc_a64_ldxwg", 8, 1 },
  { "cc_a64_pd", 4, 1 },
  { "cc_a64_pf", 4, 1 },
  { "cc_a64_pushx8", 4, 1 },
  { "cc_a64_pushx9", 4, 1 },
  { "cc_a64_resd", 4, 1 },
  { "cc_a64_resf", 4, 1 },
  { "cc_a64_resv", 4, 1 },
  { "cc_a64_retd", 4, 1 },
  { "cc_a64_retdm", 4, 1 },
  { "cc_a64_retf", 4, 1 },
  { "cc_a64_rethm", 4, 1 },
  { "cc_a64_retq", 4, 1 },
  { "cc_a64_retqm", 4, 1 },
  { "cc_a64_retsm", 4, 1 },
  { "cc_a64_retw1", 4, 1 },
  { "cc_a64_retw2", 8, 1 },
  { "cc_a64_room", 4, 1 },
  { "cc_a64_rstd", 4, 1 },
  { "cc_a64_rsth", 4, 1 },
  { "cc_a64_rstq", 4, 1 },
  { "cc_a64_rsts", 4, 1 },
  { "cc_a64_rstx", 4, 1 },
  { "cc_a64_saveq", 16, 1 },
  { "cc_a64_savex", 16, 1 },
  { "cc_a64_stadr", 8, 1 },
  { "cc_a64_stadrg", 8, 1 },
  { "cc_a64_stk", 8, 1 },
  { "cc_a64_stkg", 8, 1 },
  { "cc_a64_stkw", 12, 1 },
  { "cc_a64_stkwg", 12, 1 },
  { "cc_a64_vas1", 24, 1 },
  { "cc_a64_vas2", 24, 1 },
  { "cc_a64_vav", 52, 1 },
  { "cc_a64_vav16", 64, 1 },
  { "cc_a64_vax", 52, 1 },
  { "cc_a64_vax16", 76, 1 },
  { "cc_a64_vhd", 12, 1 },
  { "cc_a64_vhh", 12, 1 },
  { "cc_a64_vhq", 12, 1 },
  { "cc_a64_vhs", 12, 1 },
  { "cc_a64_x8", 4, 1 },
  { "cc_abi", 4, 1 },
  { "cc_add", 4, 1 },
  { "cc_add_p", 8, 1 },
  { "cc_addfp", 4, 1 },
  { "cc_addfp_l", 4, 1 },
  { "cc_addpi", 4, 1 },
  { "cc_addreg", 4, 1 },
  { "cc_addsl", 4, 1 },
  { "cc_addtls", 12, 1 },
  { "cc_addx", 4, 1 },
  { "cc_addx_p", 12, 1 },
  { "cc_addxd", 4, 1 },
  { "cc_alfl", 16, 1 },
  { "cc_alloca", 76, 1 },
  { "cc_alpush", 24, 1 },
  { "cc_alsync", 24, 1 },
  { "cc_and", 4, 1 },
  { "cc_and_p", 8, 1 },
  { "cc_andni", 8, 1 },
  { "cc_andpi", 8, 1 },
  { "cc_andt", 4, 1 },
  { "cc_arg", 4, 1 },
  { "cc_argoff", 4, 1 },
  { "cc_args2_p", 16, 1 },
  { "cc_bool", 8, 1 },
  { "cc_bool_p", 12, 1 },
  { "cc_call", 4, 1 },
  { "cc_call_l", 4, 1 },
  { "cc_calll", 4, 1 },
  { "cc_ctargs", 8, 1 },
  { "cc_ctreg", 4, 1 },
  { "cc_cvt_d_h", 12, 1 },
  { "cc_cvt_d_l", 8, 1 },
  { "cc_cvt_d_lu", 8, 1 },
  { "cc_cvt_d_s", 12, 1 },
  { "cc_cvt_h_d", 12, 1 },
  { "cc_cvt_h_s", 12, 1 },
  { "cc_cvt_l_d", 8, 1 },
  { "cc_cvt_l_s", 8, 1 },
  { "cc_cvt_lu_d", 8, 1 },
  { "cc_cvt_lu_s", 8, 1 },
  { "cc_cvt_s_d", 12, 1 },
  { "cc_cvt_s_h", 12, 1 },
  { "cc_cvt_s_l", 8, 1 },
  { "cc_cvt_s_lu", 8, 1 },
  { "cc_div", 12, 1 },
  { "cc_divu", 12, 1 },
  { "cc_drop", 4, 1 },
  { "cc_enter", 8, 1 },
  { "cc_entryoff", 4, 1 },
  { "cc_eq", 8, 1 },
  { "cc_eq_p", 20, 1 },
  { "cc_ext_i16", 4, 1 },
  { "cc_ext_i32", 4, 1 },
  { "cc_ext_i8", 4, 1 },
  { "cc_ext_lp", 4, 1 },
  { "cc_ext_lpu", 4, 1 },
  { "cc_ext_p", 4, 1 },
  { "cc_ext_pu", 4, 1 },
  { "cc_ext_u16", 4, 1 },
  { "cc_ext_u32", 4, 1 },
  { "cc_ext_u8", 4, 1 },
  { "cc_fadd_d", 16, 1 },
  { "cc_fadd_s", 16, 1 },
  { "cc_fdiv_d", 16, 1 },
  { "cc_fdiv_s", 16, 1 },
  { "cc_feq_d", 16, 1 },
  { "cc_feq_s", 16, 1 },
  { "cc_fge_d", 16, 1 },
  { "cc_fge_s", 16, 1 },
  { "cc_fgt_d", 16, 1 },
  { "cc_fgt_s", 16, 1 },
  { "cc_fixed", 4, 1 },
  { "cc_fle_d", 16, 1 },
  { "cc_fle_s", 16, 1 },
  { "cc_flt_d", 16, 1 },
  { "cc_flt_s", 16, 1 },
  { "cc_fmul_d", 16, 1 },
  { "cc_fmul_s", 16, 1 },
  { "cc_fne_d", 16, 1 },
  { "cc_fne_s", 16, 1 },
  { "cc_fneg_d", 12, 1 },
  { "cc_fneg_q", 36, 1 },
  { "cc_fneg_s", 12, 1 },
  { "cc_fpa", 4, 1 },
  { "cc_fromsc", 4, 1 },
  { "cc_fsub_d", 16, 1 },
  { "cc_fsub_s", 16, 1 },
  { "cc_ge", 8, 1 },
  { "cc_ge_p", 12, 1 },
  { "cc_getreg", 4, 1 },
  { "cc_geu", 8, 1 },
  { "cc_geu_p", 12, 1 },
  { "cc_global", 8, 1 },
  { "cc_gt", 8, 1 },
  { "cc_gt_p", 12, 1 },
  { "cc_gtu", 8, 1 },
  { "cc_gtu_p", 12, 1 },
  { "cc_inv", 4, 1 },
  { "cc_inv_p", 8, 1 },
  { "cc_irel", 4, 1 },
  { "cc_jeq", 8, 1 },
  { "cc_jeqni", 8, 1 },
  { "cc_jeqpi", 8, 1 },
  { "cc_jeqr", 8, 1 },
  { "cc_jeqrr", 8, 1 },
  { "cc_jge", 8, 1 },
  { "cc_jgeni", 8, 1 },
  { "cc_jgepi", 8, 1 },
  { "cc_jger", 8, 1 },
  { "cc_jgerr", 8, 1 },
  { "cc_jgeu", 8, 1 },
  { "cc_jgeuni", 8, 1 },
  { "cc_jgeupi", 8, 1 },
  { "cc_jgeur", 8, 1 },
  { "cc_jgeurr", 8, 1 },
  { "cc_jgt", 8, 1 },
  { "cc_jgtni", 8, 1 },
  { "cc_jgtpi", 8, 1 },
  { "cc_jgtr", 8, 1 },
  { "cc_jgtrr", 8, 1 },
  { "cc_jgtu", 8, 1 },
  { "cc_jgtuni", 8, 1 },
  { "cc_jgtupi", 8, 1 },
  { "cc_jgtur", 8, 1 },
  { "cc_jgturr", 8, 1 },
  { "cc_jle", 8, 1 },
  { "cc_jleni", 8, 1 },
  { "cc_jlepi", 8, 1 },
  { "cc_jler", 8, 1 },
  { "cc_jlerr", 8, 1 },
  { "cc_jleu", 8, 1 },
  { "cc_jleuni", 8, 1 },
  { "cc_jleupi", 8, 1 },
  { "cc_jleur", 8, 1 },
  { "cc_jleurr", 8, 1 },
  { "cc_jlt", 8, 1 },
  { "cc_jltni", 8, 1 },
  { "cc_jltpi", 8, 1 },
  { "cc_jltr", 8, 1 },
  { "cc_jltrr", 8, 1 },
  { "cc_jltu", 8, 1 },
  { "cc_jltuni", 8, 1 },
  { "cc_jltupi", 8, 1 },
  { "cc_jltur", 8, 1 },
  { "cc_jlturr", 8, 1 },
  { "cc_jmp", 4, 1 },
  { "cc_jne", 8, 1 },
  { "cc_jneni", 8, 1 },
  { "cc_jnepi", 8, 1 },
  { "cc_jner", 8, 1 },
  { "cc_jnerr", 8, 1 },
  { "cc_jnz", 8, 1 },
  { "cc_jnz_p", 12, 1 },
  { "cc_jv", 4, 1 },
  { "cc_jz", 8, 1 },
  { "cc_jz_p", 12, 1 },
  { "cc_l", 4, 1 },
  { "cc_lddx_i16", 4, 1 },
  { "cc_lddx_i32", 4, 1 },
  { "cc_lddx_i64", 4, 1 },
  { "cc_lddx_i8", 4, 1 },
  { "cc_lddx_u16", 4, 1 },
  { "cc_lddx_u32", 4, 1 },
  { "cc_lddx_u64", 4, 1 },
  { "cc_lddx_u8", 4, 1 },
  { "cc_ldfm_i16", 8, 1 },
  { "cc_ldfm_i32", 8, 1 },
  { "cc_ldfm_i64", 8, 1 },
  { "cc_ldfm_i8", 8, 1 },
  { "cc_ldfm_u16", 8, 1 },
  { "cc_ldfm_u32", 8, 1 },
  { "cc_ldfm_u64", 8, 1 },
  { "cc_ldfm_u8", 8, 1 },
  { "cc_ldfp_i16", 4, 1 },
  { "cc_ldfp_i32", 4, 1 },
  { "cc_ldfp_i64", 4, 1 },
  { "cc_ldfp_i8", 4, 1 },
  { "cc_ldfp_u16", 4, 1 },
  { "cc_ldfp_u32", 4, 1 },
  { "cc_ldfp_u64", 4, 1 },
  { "cc_ldfp_u8", 4, 1 },
  { "cc_ldfx_i16", 12, 1 },
  { "cc_ldfx_i32", 12, 1 },
  { "cc_ldfx_i64", 12, 1 },
  { "cc_ldfx_i8", 12, 1 },
  { "cc_ldfx_u16", 12, 1 },
  { "cc_ldfx_u32", 12, 1 },
  { "cc_ldfx_u64", 12, 1 },
  { "cc_ldfx_u8", 12, 1 },
  { "cc_ldr_i16", 4, 1 },
  { "cc_ldr_i32", 4, 1 },
  { "cc_ldr_i64", 4, 1 },
  { "cc_ldr_i8", 4, 1 },
  { "cc_ldr_u16", 4, 1 },
  { "cc_ldr_u32", 4, 1 },
  { "cc_ldr_u64", 4, 1 },
  { "cc_ldr_u8", 4, 1 },
  { "cc_ldrd_i16", 4, 1 },
  { "cc_ldrd_i32", 4, 1 },
  { "cc_ldrd_i64", 4, 1 },
  { "cc_ldrd_i8", 4, 1 },
  { "cc_ldrd_u16", 4, 1 },
  { "cc_ldrd_u32", 4, 1 },
  { "cc_ldrd_u64", 4, 1 },
  { "cc_ldrd_u8", 4, 1 },
  { "cc_ldrl_i16", 4, 1 },
  { "cc_ldrl_i32", 4, 1 },
  { "cc_ldrl_i64", 4, 1 },
  { "cc_ldrl_i8", 4, 1 },
  { "cc_ldrl_u16", 4, 1 },
  { "cc_ldrl_u32", 4, 1 },
  { "cc_ldrl_u64", 4, 1 },
  { "cc_ldrl_u8", 4, 1 },
  { "cc_ldrm_i16", 4, 1 },
  { "cc_ldrm_i32", 4, 1 },
  { "cc_ldrm_i64", 4, 1 },
  { "cc_ldrm_i8", 4, 1 },
  { "cc_ldrm_u16", 4, 1 },
  { "cc_ldrm_u32", 4, 1 },
  { "cc_ldrm_u64", 4, 1 },
  { "cc_ldrm_u8", 4, 1 },
  { "cc_le", 8, 1 },
  { "cc_le_p", 12, 1 },
  { "cc_leave", 12, 1 },
  { "cc_leu", 8, 1 },
  { "cc_leu_p", 12, 1 },
  { "cc_li_big", 16, 1 },
  { "cc_li_neg", 4, 1 },
  { "cc_li_neg32", 8, 1 },
  { "cc_li_pos", 4, 1 },
  { "cc_li_pos32", 8, 1 },
  { "cc_load_i16", 4, 1 },
  { "cc_load_i32", 4, 1 },
  { "cc_load_i64", 4, 1 },
  { "cc_load_i8", 4, 1 },
  { "cc_load_p", 8, 1 },
  { "cc_load_u16", 4, 1 },
  { "cc_load_u32", 4, 1 },
  { "cc_load_u64", 4, 1 },
  { "cc_load_u8", 4, 1 },
  { "cc_lt", 8, 1 },
  { "cc_lt_p", 12, 1 },
  { "cc_ltu", 8, 1 },
  { "cc_ltu_p", 12, 1 },
  { "cc_mul", 4, 1 },
  { "cc_mul_p", 16, 1 },
  { "cc_mulx", 4, 1 },
  { "cc_mulx_l", 4, 1 },
  { "cc_ne", 8, 1 },
  { "cc_ne_p", 20, 1 },
  { "cc_neg", 4, 1 },
  { "cc_neg_p", 8, 1 },
  { "cc_not", 8, 1 },
  { "cc_not_p", 12, 1 },
  { "cc_or", 4, 1 },
  { "cc_or_p", 8, 1 },
  { "cc_orni", 8, 1 },
  { "cc_orpi", 8, 1 },
  { "cc_param", 4, 1 },
  { "cc_pop", 4, 1 },
  { "cc_pop_p", 8, 1 },
  { "cc_ptrd1", 4, 1 },
  { "cc_ptrdiff", 8, 1 },
  { "cc_push", 4, 1 },
  { "cc_push_p", 8, 1 },
  { "cc_raddpi", 4, 1 },
  { "cc_raddrr", 4, 1 },
  { "cc_raddxd", 4, 1 },
  { "cc_rem", 8, 1 },
  { "cc_remu", 8, 1 },
  { "cc_rincpi", 4, 1 },
  { "cc_rrest", 4, 1 },
  { "cc_rsave", 4, 1 },
  { "cc_rshliu", 4, 1 },
  { "cc_rushri", 4, 1 },
  { "cc_sar", 4, 1 },
  { "cc_sar_p", 40, 1 },
  { "cc_sari", 4, 1 },
  { "cc_setreg", 4, 1 },
  { "cc_settls", 8, 1 },
  { "cc_shl", 4, 1 },
  { "cc_shl_p", 40, 1 },
  { "cc_shli", 4, 1 },
  { "cc_shliu", 4, 1 },
  { "cc_shr", 4, 1 },
  { "cc_shr_p", 40, 1 },
  { "cc_shri", 4, 1 },
  { "cc_slot", 4, 1 },
  { "cc_spfp", 4, 1 },
  { "cc_spfpi", 4, 1 },
  { "cc_stfm_16", 8, 1 },
  { "cc_stfm_32", 8, 1 },
  { "cc_stfm_64", 8, 1 },
  { "cc_stfm_8", 8, 1 },
  { "cc_stfp_16", 4, 1 },
  { "cc_stfp_32", 4, 1 },
  { "cc_stfp_64", 4, 1 },
  { "cc_stfp_8", 4, 1 },
  { "cc_stfx_16", 12, 1 },
  { "cc_stfx_32", 12, 1 },
  { "cc_stfx_64", 12, 1 },
  { "cc_stfx_8", 12, 1 },
  { "cc_store_16", 4, 1 },
  { "cc_store_32", 4, 1 },
  { "cc_store_64", 4, 1 },
  { "cc_store_8", 4, 1 },
  { "cc_store_p", 8, 1 },
  { "cc_str_16", 4, 1 },
  { "cc_str_32", 4, 1 },
  { "cc_str_64", 4, 1 },
  { "cc_str_8", 4, 1 },
  { "cc_sub", 4, 1 },
  { "cc_sub_p", 8, 1 },
  { "cc_subpi", 4, 1 },
  { "cc_subreg", 4, 1 },
  { "cc_swap", 12, 1 },
  { "cc_sysarg", 4, 1 },
  { "cc_syscall", 8, 1 },
  { "cc_text", 8, 1 },
  { "cc_tls", 4, 1 },
  { "cc_tlsend", 4, 1 },
  { "cc_toarg", 4, 1 },
  { "cc_tosc", 4, 1 },
  { "cc_uw", 8, 1 },
  { "cc_uwl", 4, 1 },
  { "cc_v", 4, 1 },
  { "cc_wadd", 4, 1 },
  { "cc_wmul", 4, 1 },
  { "cc_word", 4, 1 },
  { "cc_wsub", 4, 1 },
  { "cc_x", 4, 1 },
  { "cc_xor", 4, 1 },
  { "cc_xor_p", 8, 1 },
  { "cc_xorni", 8, 1 },
  { "cc_xorpi", 8, 1 },
  { "cc_zero", 12, 1 },
  { "cinc", 4, 1 },
  { "cmn", 4, 1 },
  { "cmni", 4, 1 },
  { "cmniw", 4, 1 },
  { "cmnw", 4, 1 },
  { "cmp", 4, 1 },
  { "cmpi", 4, 1 },
  { "cmpiw", 4, 1 },
  { "cmpw", 4, 1 },
  { "cneg", 4, 1 },
  { "cs", 4, 1 },
  { "cset", 4, 1 },
  { "csetm", 4, 1 },
  { "elf_base", 4, 1 },
  { "elf_header", 120, 1 },
  { "elf_header_tls", 120, 1 },
  { "eq", 4, 1 },
  { "from_base", 4, 1 },
  { "ge", 4, 1 },
  { "gt", 4, 1 },
  { "hi", 4, 1 },
  { "host_name_len", 4, 1 },
  { "hs", 4, 1 },
  { "invcond", 4, 1 },
  { "j", 4, 1 },
  { "la", 8, 1 },
  { "le", 4, 1 },
  { "li", 16, 1 },
  { "liw", 8, 1 },
  { "lo", 4, 1 },
  { "lo12", 4, 1 },
  { "load_align", 4, 1 },
  { "load_bytes", 4, 1 },
  { "load_count", 20, 1 },
  { "load_header", 56, 1 },
  { "loads", 56, 1 },
  { "ls", 4, 1 },
  { "lsl", 4, 1 },
  { "lsl_immr", 8, 1 },
  { "lslw", 4, 1 },
  { "lslw_immr", 8, 1 },
  { "lsr", 4, 1 },
  { "lsrw", 4, 1 },
  { "lt", 4, 1 },
  { "mi", 4, 1 },
  { "mneg", 4, 1 },
  { "mov", 4, 1 },
  { "mov.sp", 4, 1 },
  { "movw", 4, 1 },
  { "mul", 4, 1 },
  { "mulw", 4, 1 },
  { "mvn", 4, 1 },
  { "mvnw", 4, 1 },
  { "ne", 4, 1 },
  { "neg", 4, 1 },
  { "negs", 4, 1 },
  { "negw", 4, 1 },
  { "nv", 4, 1 },
  { "pagerel", 12, 1 },
  { "pl", 4, 1 },
  { "program_headers", 56, 1 },
  { "ror", 4, 1 },
  { "rorw", 4, 1 },
  { "rv.add", 4, 1 },
  { "rv.addi", 12, 1 },
  { "rv.and", 4, 1 },
  { "rv.andi", 12, 1 },
  { "rv.beq", 8, 1 },
  { "rv.beqz", 4, 1 },
  { "rv.bge", 8, 1 },
  { "rv.bgeu", 8, 1 },
  { "rv.bgez", 8, 1 },
  { "rv.bgt", 8, 1 },
  { "rv.bgtu", 8, 1 },
  { "rv.ble", 8, 1 },
  { "rv.blez", 8, 1 },
  { "rv.blt", 8, 1 },
  { "rv.bltu", 8, 1 },
  { "rv.bltz", 8, 1 },
  { "rv.bne", 8, 1 },
  { "rv.bnez", 4, 1 },
  { "rv.call", 8, 1 },
  { "rv.divu", 12, 1 },
  { "rv.ecall", 16, 1 },
  { "rv.fence.i", 8, 1 },
  { "rv.hi16", 8, 1 },
  { "rv.imm", 8, 1 },
  { "rv.j", 4, 1 },
  { "rv.jalr", 16, 1 },
  { "rv.jitcall", 64, 1 },
  { "rv.jr", 4, 1 },
  { "rv.la", 8, 1 },
  { "rv.lbu", 12, 1 },
  { "rv.ld", 12, 1 },
  { "rv.ldword", 12, 1 },
  { "rv.li", 8, 1 },
  { "rv.li32", 12, 1 },
  { "rv.lui", 12, 1 },
  { "rv.mul", 4, 1 },
  { "rv.mv", 4, 1 },
  { "rv.neg", 4, 1 },
  { "rv.or", 4, 1 },
  { "rv.remu", 8, 1 },
  { "rv.ret", 4, 1 },
  { "rv.sb", 12, 1 },
  { "rv.sd", 12, 1 },
  { "rv.seqz", 8, 1 },
  { "rv.sll", 4, 1 },
  { "rv.slli", 4, 1 },
  { "rv.sltu", 8, 1 },
  { "rv.sra", 4, 1 },
  { "rv.srai", 4, 1 },
  { "rv.srl", 4, 1 },
  { "rv.srli", 4, 1 },
  { "rv.start", 4, 1 },
  { "rv.sub", 4, 1 },
  { "rv.xor", 4, 1 },
  { "smull", 4, 1 },
  { "stack_header", 56, 1 },
  { "sxtb", 4, 1 },
  { "sxth", 4, 1 },
  { "sxtw", 4, 1 },
  { "tls_align", 8, 1 },
  { "tls_header", 56, 1 },
  { "tls_size", 4, 1 },
  { "tprel", 16, 1 },
  { "tst", 4, 1 },
  { "tsti", 4, 1 },
  { "tstw", 4, 1 },
  { "umull", 4, 1 },
  { "uxtb", 4, 1 },
  { "uxth", 4, 1 },
  { "uxtw", 4, 1 },
  { "vc", 4, 1 },
  { "vs", 4, 1 },
  { 0, 0, 0 } /* } sizetab */
};
static struct msz size_x64[] = {
/* sizetab x86_64 { (tools/dev/opt/gentab.pl) */
  { "addq", 3, 1 },
  { "addq.i", 7, 1 },
  { "addq.i8", 4, 1 },
  { "addq.m", 8, 1 },
  { "addq.mi", 12, 1 },
  { "addq.mi8", 9, 1 },
  { "addq.mr", 8, 1 },
  { "addq.x", 8, 1 },
  { "addq.xi", 12, 1 },
  { "addq.xi8", 9, 1 },
  { "addq.xr", 8, 1 },
  { "andq", 3, 1 },
  { "andq.i", 7, 1 },
  { "andq.i8", 4, 1 },
  { "andq.m", 8, 1 },
  { "andq.mi", 12, 1 },
  { "andq.mi8", 9, 1 },
  { "andq.mr", 8, 1 },
  { "andq.x", 8, 1 },
  { "andq.xi", 12, 1 },
  { "andq.xi8", 9, 1 },
  { "andq.xr", 8, 1 },
  { "cc_add", 3, 1 },
  { "cc_add_p", 6, 1 },
  { "cc_addfp", 3, 1 },
  { "cc_addfp_l", 3, 1 },
  { "cc_addpi", 7, 1 },
  { "cc_addpi_s1", 4, 1 },
  { "cc_addreg", 3, 1 },
  { "cc_addtls", 9, 1 },
  { "cc_addx", 3, 1 },
  { "cc_addx_p", 13, 1 },
  { "cc_addxd", 7, 1 },
  { "cc_addxd_s1", 4, 1 },
  { "cc_alfl", 11, 1 },
  { "cc_alloca", 87, 1 },
  { "cc_alpush", 15, 1 },
  { "cc_alsync", 16, 1 },
  { "cc_and", 3, 1 },
  { "cc_and_p", 6, 1 },
  { "cc_andni", 7, 1 },
  { "cc_andni_s1", 4, 1 },
  { "cc_andpi", 7, 1 },
  { "cc_andpi_s1", 4, 1 },
  { "cc_andt", 3, 1 },
  { "cc_arg", 8, 1 },
  { "cc_arg_s1", 5, 1 },
  { "cc_args2_p", 12, 1 },
  { "cc_bool", 11, 1 },
  { "cc_bool_p", 11, 1 },
  { "cc_call", 5, 1 },
  { "cc_call_l", 182, 1 },
  { "cc_call_l_s1", 174, 1 },
  { "cc_calll", 3, 1 },
  { "cc_ctargs", 16, 1 },
  { "cc_ctargs_s1", 8, 1 },
  { "cc_cvt_d_dm", 20, 1 },
  { "cc_cvt_d_l", 10, 1 },
  { "cc_cvt_d_lu", 62, 1 },
  { "cc_cvt_d_lu_s1", 59, 1 },
  { "cc_cvt_d_s", 15, 1 },
  { "cc_cvt_dm_d", 26, 1 },
  { "cc_cvt_dm_l", 26, 1 },
  { "cc_cvt_dm_lu", 67, 1 },
  { "cc_cvt_dm_lu_s1", 64, 1 },
  { "cc_cvt_dm_s", 26, 1 },
  { "cc_cvt_l_d", 10, 1 },
  { "cc_cvt_l_dm", 77, 1 },
  { "cc_cvt_l_dm_s1", 71, 1 },
  { "cc_cvt_l_s", 10, 1 },
  { "cc_cvt_lu_d", 65, 1 },
  { "cc_cvt_lu_dm", 167, 1 },
  { "cc_cvt_lu_dm_s1", 154, 1 },
  { "cc_cvt_lu_s", 60, 1 },
  { "cc_cvt_q_dm", 66, 1 },
  { "cc_cvt_q_dm_s1", 48, 1 },
  { "cc_cvt_s_d", 15, 1 },
  { "cc_cvt_s_dm", 23, 1 },
  { "cc_cvt_s_l", 10, 1 },
  { "cc_cvt_s_lu", 62, 1 },
  { "cc_cvt_s_lu_s1", 59, 1 },
  { "cc_div", 19, 1 },
  { "cc_divu", 20, 1 },
  { "cc_drop", 7, 1 },
  { "cc_drop_s1", 4, 1 },
  { "cc_enter", 5, 1 },
  { "cc_eq", 11, 1 },
  { "cc_eq_p", 17, 1 },
  { "cc_ext_i16", 4, 1 },
  { "cc_ext_i32", 3, 1 },
  { "cc_ext_i8", 4, 1 },
  { "cc_ext_lp", 7, 1 },
  { "cc_ext_lpu", 7, 1 },
  { "cc_ext_p", 7, 1 },
  { "cc_ext_pu", 7, 1 },
  { "cc_ext_u16", 4, 1 },
  { "cc_ext_u32", 3, 1 },
  { "cc_ext_u8", 4, 1 },
  { "cc_fadd_d", 20, 1 },
  { "cc_fadd_dm", 32, 1 },
  { "cc_fadd_s", 20, 1 },
  { "cc_fdiv_d", 20, 1 },
  { "cc_fdiv_dm", 32, 1 },
  { "cc_fdiv_s", 20, 1 },
  { "cc_feq_d", 30, 1 },
  { "cc_feq_dm", 35, 1 },
  { "cc_feq_s", 29, 1 },
  { "cc_fge_d", 23, 1 },
  { "cc_fge_dm", 28, 1 },
  { "cc_fge_s", 22, 1 },
  { "cc_fgt_d", 23, 1 },
  { "cc_fgt_dm", 28, 1 },
  { "cc_fgt_s", 22, 1 },
  { "cc_fle_d", 23, 1 },
  { "cc_fle_dm", 28, 1 },
  { "cc_fle_s", 22, 1 },
  { "cc_flt_d", 23, 1 },
  { "cc_flt_dm", 28, 1 },
  { "cc_flt_s", 22, 1 },
  { "cc_fmul_d", 20, 1 },
  { "cc_fmul_dm", 32, 1 },
  { "cc_fmul_s", 20, 1 },
  { "cc_fne_d", 30, 1 },
  { "cc_fne_dm", 35, 1 },
  { "cc_fne_s", 29, 1 },
  { "cc_fneg_d", 5, 1 },
  { "cc_fneg_dm", 47, 1 },
  { "cc_fneg_dm_s1", 29, 1 },
  { "cc_fneg_q", 43, 1 },
  { "cc_fneg_q_s1", 25, 1 },
  { "cc_fneg_s", 5, 1 },
  { "cc_fpa", 8, 1 },
  { "cc_fpa_s1", 4, 1 },
  { "cc_fsub_d", 20, 1 },
  { "cc_fsub_dm", 32, 1 },
  { "cc_fsub_s", 20, 1 },
  { "cc_ge", 11, 1 },
  { "cc_ge_p", 14, 1 },
  { "cc_getreg", 3, 1 },
  { "cc_geu", 11, 1 },
  { "cc_geu_p", 14, 1 },
  { "cc_global", 7, 1 },
  { "cc_gt", 11, 1 },
  { "cc_gt_p", 14, 1 },
  { "cc_gtu", 11, 1 },
  { "cc_gtu_p", 14, 1 },
  { "cc_inv", 3, 1 },
  { "cc_inv_p", 6, 1 },
  { "cc_jeq", 9, 1 },
  { "cc_jeqni", 13, 1 },
  { "cc_jeqni_s1", 10, 1 },
  { "cc_jeqpi", 13, 1 },
  { "cc_jeqpi_s1", 10, 1 },
  { "cc_jeqr", 9, 1 },
  { "cc_jeqrr", 9, 1 },
  { "cc_jge", 9, 1 },
  { "cc_jgeni", 13, 1 },
  { "cc_jgeni_s1", 10, 1 },
  { "cc_jgepi", 13, 1 },
  { "cc_jgepi_s1", 10, 1 },
  { "cc_jger", 9, 1 },
  { "cc_jgerr", 9, 1 },
  { "cc_jgeu", 9, 1 },
  { "cc_jgeuni", 13, 1 },
  { "cc_jgeuni_s1", 10, 1 },
  { "cc_jgeupi", 13, 1 },
  { "cc_jgeupi_s1", 10, 1 },
  { "cc_jgeur", 9, 1 },
  { "cc_jgeurr", 9, 1 },
  { "cc_jgt", 9, 1 },
  { "cc_jgtni", 13, 1 },
  { "cc_jgtni_s1", 10, 1 },
  { "cc_jgtpi", 13, 1 },
  { "cc_jgtpi_s1", 10, 1 },
  { "cc_jgtr", 9, 1 },
  { "cc_jgtrr", 9, 1 },
  { "cc_jgtu", 9, 1 },
  { "cc_jgtuni", 13, 1 },
  { "cc_jgtuni_s1", 10, 1 },
  { "cc_jgtupi", 13, 1 },
  { "cc_jgtupi_s1", 10, 1 },
  { "cc_jgtur", 9, 1 },
  { "cc_jgturr", 9, 1 },
  { "cc_jle", 9, 1 },
  { "cc_jleni", 13, 1 },
  { "cc_jleni_s1", 10, 1 },
  { "cc_jlepi", 13, 1 },
  { "cc_jlepi_s1", 10, 1 },
  { "cc_jler", 9, 1 },
  { "cc_jlerr", 9, 1 },
  { "cc_jleu", 9, 1 },
  { "cc_jleuni", 13, 1 },
  { "cc_jleuni_s1", 10, 1 },
  { "cc_jleupi", 13, 1 },
  { "cc_jleupi_s1", 10, 1 },
  { "cc_jleur", 9, 1 },
  { "cc_jleurr", 9, 1 },
  { "cc_jlt", 9, 1 },
  { "cc_jltni", 13, 1 },
  { "cc_jltni_s1", 10, 1 },
  { "cc_jltpi", 13, 1 },
  { "cc_jltpi_s1", 10, 1 },
  { "cc_jltr", 9, 1 },
  { "cc_jltrr", 9, 1 },
  { "cc_jltu", 9, 1 },
  { "cc_jltuni", 13, 1 },
  { "cc_jltuni_s1", 10, 1 },
  { "cc_jltupi", 13, 1 },
  { "cc_jltupi_s1", 10, 1 },
  { "cc_jltur", 9, 1 },
  { "cc_jlturr", 9, 1 },
  { "cc_jmp", 5, 1 },
  { "cc_jne", 9, 1 },
  { "cc_jneni", 13, 1 },
  { "cc_jneni_s1", 10, 1 },
  { "cc_jnepi", 13, 1 },
  { "cc_jnepi_s1", 10, 1 },
  { "cc_jner", 9, 1 },
  { "cc_jnerr", 9, 1 },
  { "cc_jnz", 9, 1 },
  { "cc_jnz_p", 12, 1 },
  { "cc_jv", 3, 1 },
  { "cc_jz", 9, 1 },
  { "cc_jz_p", 12, 1 },
  { "cc_lddx_i16", 9, 1 },
  { "cc_lddx_i16_s1", 5, 1 },
  { "cc_lddx_i32", 8, 1 },
  { "cc_lddx_i32_s1", 4, 1 },
  { "cc_lddx_i64", 8, 1 },
  { "cc_lddx_i64_s1", 4, 1 },
  { "cc_lddx_i8", 9, 1 },
  { "cc_lddx_i8_s1", 5, 1 },
  { "cc_lddx_u16", 9, 1 },
  { "cc_lddx_u16_s1", 5, 1 },
  { "cc_lddx_u32", 8, 1 },
  { "cc_lddx_u32_s1", 4, 1 },
  { "cc_lddx_u64", 8, 1 },
  { "cc_lddx_u64_s1", 4, 1 },
  { "cc_lddx_u8", 9, 1 },
  { "cc_lddx_u8_s1", 5, 1 },
  { "cc_ldfp_i16", 9, 1 },
  { "cc_ldfp_i16_s1", 5, 1 },
  { "cc_ldfp_i32", 8, 1 },
  { "cc_ldfp_i32_s1", 4, 1 },
  { "cc_ldfp_i64", 8, 1 },
  { "cc_ldfp_i64_s1", 4, 1 },
  { "cc_ldfp_i8", 9, 1 },
  { "cc_ldfp_i8_s1", 5, 1 },
  { "cc_ldfp_u16", 9, 1 },
  { "cc_ldfp_u16_s1", 5, 1 },
  { "cc_ldfp_u32", 8, 1 },
  { "cc_ldfp_u32_s1", 4, 1 },
  { "cc_ldfp_u64", 8, 1 },
  { "cc_ldfp_u64_s1", 4, 1 },
  { "cc_ldfp_u8", 9, 1 },
  { "cc_ldfp_u8_s1", 5, 1 },
  { "cc_ldfx_i16", 9, 1 },
  { "cc_ldfx_i16_s1", 5, 1 },
  { "cc_ldfx_i32", 8, 1 },
  { "cc_ldfx_i32_s1", 4, 1 },
  { "cc_ldfx_i64", 8, 1 },
  { "cc_ldfx_i64_s1", 4, 1 },
  { "cc_ldfx_i8", 9, 1 },
  { "cc_ldfx_i8_s1", 5, 1 },
  { "cc_ldfx_u16", 9, 1 },
  { "cc_ldfx_u16_s1", 5, 1 },
  { "cc_ldfx_u32", 8, 1 },
  { "cc_ldfx_u32_s1", 4, 1 },
  { "cc_ldfx_u64", 8, 1 },
  { "cc_ldfx_u64_s1", 4, 1 },
  { "cc_ldfx_u8", 9, 1 },
  { "cc_ldfx_u8_s1", 5, 1 },
  { "cc_ldg_i64", 7, 1 },
  { "cc_ldg_u64", 7, 1 },
  { "cc_ldix_i16", 9, 1 },
  { "cc_ldix_i16_s1", 6, 1 },
  { "cc_ldix_i32", 8, 1 },
  { "cc_ldix_i32_s1", 5, 1 },
  { "cc_ldix_i64", 8, 1 },
  { "cc_ldix_i64_s1", 5, 1 },
  { "cc_ldix_i8", 9, 1 },
  { "cc_ldix_i8_s1", 6, 1 },
  { "cc_ldix_u16", 9, 1 },
  { "cc_ldix_u16_s1", 6, 1 },
  { "cc_ldix_u32", 8, 1 },
  { "cc_ldix_u32_s1", 5, 1 },
  { "cc_ldix_u64", 8, 1 },
  { "cc_ldix_u64_s1", 5, 1 },
  { "cc_ldix_u8", 9, 1 },
  { "cc_ldix_u8_s1", 6, 1 },
  { "cc_ldr_i16", 4, 1 },
  { "cc_ldr_i32", 3, 1 },
  { "cc_ldr_i64", 3, 1 },
  { "cc_ldr_i8", 4, 1 },
  { "cc_ldr_u16", 4, 1 },
  { "cc_ldr_u32", 3, 1 },
  { "cc_ldr_u64", 3, 1 },
  { "cc_ldr_u8", 4, 1 },
  { "cc_ldrd_i16", 9, 1 },
  { "cc_ldrd_i16_s1", 5, 1 },
  { "cc_ldrd_i16_s2", 6, 1 },
  { "cc_ldrd_i32", 8, 1 },
  { "cc_ldrd_i32_s1", 4, 1 },
  { "cc_ldrd_i32_s2", 5, 1 },
  { "cc_ldrd_i64", 8, 1 },
  { "cc_ldrd_i64_s1", 4, 1 },
  { "cc_ldrd_i64_s2", 5, 1 },
  { "cc_ldrd_i8", 9, 1 },
  { "cc_ldrd_i8_s1", 5, 1 },
  { "cc_ldrd_i8_s2", 6, 1 },
  { "cc_ldrd_u16", 9, 1 },
  { "cc_ldrd_u16_s1", 5, 1 },
  { "cc_ldrd_u16_s2", 6, 1 },
  { "cc_ldrd_u32", 8, 1 },
  { "cc_ldrd_u32_s1", 4, 1 },
  { "cc_ldrd_u32_s2", 5, 1 },
  { "cc_ldrd_u64", 8, 1 },
  { "cc_ldrd_u64_s1", 4, 1 },
  { "cc_ldrd_u64_s2", 5, 1 },
  { "cc_ldrd_u8", 9, 1 },
  { "cc_ldrd_u8_s1", 5, 1 },
  { "cc_ldrd_u8_s2", 6, 1 },
  { "cc_ldrl_i16", 4, 1 },
  { "cc_ldrl_i32", 3, 1 },
  { "cc_ldrl_i64", 3, 1 },
  { "cc_ldrl_i8", 4, 1 },
  { "cc_ldrl_u16", 4, 1 },
  { "cc_ldrl_u32", 3, 1 },
  { "cc_ldrl_u64", 3, 1 },
  { "cc_ldrl_u8", 4, 1 },
  { "cc_ldrm_i16", 9, 1 },
  { "cc_ldrm_i16_s1", 4, 1 },
  { "cc_ldrm_i16_s2", 5, 1 },
  { "cc_ldrm_i16_s3", 5, 1 },
  { "cc_ldrm_i32", 8, 1 },
  { "cc_ldrm_i32_s1", 3, 1 },
  { "cc_ldrm_i32_s2", 4, 1 },
  { "cc_ldrm_i32_s3", 4, 1 },
  { "cc_ldrm_i64", 8, 1 },
  { "cc_ldrm_i64_s1", 3, 1 },
  { "cc_ldrm_i64_s2", 4, 1 },
  { "cc_ldrm_i64_s3", 4, 1 },
  { "cc_ldrm_i8", 9, 1 },
  { "cc_ldrm_i8_s1", 4, 1 },
  { "cc_ldrm_i8_s2", 5, 1 },
  { "cc_ldrm_i8_s3", 5, 1 },
  { "cc_ldrm_u16", 9, 1 },
  { "cc_ldrm_u16_s1", 4, 1 },
  { "cc_ldrm_u16_s2", 5, 1 },
  { "cc_ldrm_u16_s3", 5, 1 },
  { "cc_ldrm_u32", 8, 1 },
  { "cc_ldrm_u32_s1", 3, 1 },
  { "cc_ldrm_u32_s2", 4, 1 },
  { "cc_ldrm_u32_s3", 4, 1 },
  { "cc_ldrm_u64", 8, 1 },
  { "cc_ldrm_u64_s1", 3, 1 },
  { "cc_ldrm_u64_s2", 4, 1 },
  { "cc_ldrm_u64_s3", 4, 1 },
  { "cc_ldrm_u8", 9, 1 },
  { "cc_ldrm_u8_s1", 4, 1 },
  { "cc_ldrm_u8_s2", 5, 1 },
  { "cc_ldrm_u8_s3", 5, 1 },
  { "cc_le", 11, 1 },
  { "cc_le_p", 14, 1 },
  { "cc_leaix", 8, 1 },
  { "cc_leaix_s1", 5, 1 },
  { "cc_leave", 6, 1 },
  { "cc_leu", 11, 1 },
  { "cc_leu_p", 14, 1 },
  { "cc_li_big", 10, 1 },
  { "cc_li_neg", 7, 1 },
  { "cc_li_neg32", 7, 1 },
  { "cc_li_pos", 7, 1 },
  { "cc_li_pos32", 7, 1 },
  { "cc_load_i16", 9, 1 },
  { "cc_load_i16_s1", 4, 1 },
  { "cc_load_i32", 8, 1 },
  { "cc_load_i32_s1", 3, 1 },
  { "cc_load_i64", 8, 1 },
  { "cc_load_i64_s1", 3, 1 },
  { "cc_load_i8", 9, 1 },
  { "cc_load_i8_s1", 4, 1 },
  { "cc_load_p", 16, 1 },
  { "cc_load_u16", 9, 1 },
  { "cc_load_u16_s1", 4, 1 },
  { "cc_load_u32", 8, 1 },
  { "cc_load_u32_s1", 3, 1 },
  { "cc_load_u64", 8, 1 },
  { "cc_load_u64_s1", 3, 1 },
  { "cc_load_u8", 9, 1 },
  { "cc_load_u8_s1", 4, 1 },
  { "cc_lt", 11, 1 },
  { "cc_lt_p", 14, 1 },
  { "cc_ltu", 11, 1 },
  { "cc_ltu_p", 14, 1 },
  { "cc_mul", 4, 1 },
  { "cc_mul_p", 17, 1 },
  { "cc_mulx", 4, 1 },
  { "cc_mulx_l", 4, 1 },
  { "cc_ne", 11, 1 },
  { "cc_ne_p", 17, 1 },
  { "cc_neg", 3, 1 },
  { "cc_neg_p", 13, 1 },
  { "cc_not", 11, 1 },
  { "cc_not_p", 11, 1 },
  { "cc_or", 3, 1 },
  { "cc_or_p", 6, 1 },
  { "cc_orni", 7, 1 },
  { "cc_orni_s1", 4, 1 },
  { "cc_orpi", 7, 1 },
  { "cc_orpi_s1", 4, 1 },
  { "cc_param", 3, 1 },
  { "cc_pop", 2, 1 },
  { "cc_pop_p", 4, 1 },
  { "cc_ptrd1", 6, 1 },
  { "cc_ptrdiff", 15, 1 },
  { "cc_ptrdp", 27, 1 },
  { "cc_ptrdp_s1", 24, 1 },
  { "cc_push", 2, 1 },
  { "cc_push_p", 4, 1 },
  { "cc_raddpi", 8, 1 },
  { "cc_raddpi_s1", 4, 1 },
  { "cc_raddpi_s2", 5, 1 },
  { "cc_raddrr", 8, 1 },
  { "cc_raddrr_s1", 5, 1 },
  { "cc_raddxd", 8, 1 },
  { "cc_raddxd_s1", 4, 1 },
  { "cc_raddxd_s2", 5, 1 },
  { "cc_rem", 22, 1 },
  { "cc_remu", 23, 1 },
  { "cc_rincpi", 8, 1 },
  { "cc_rincpi_s1", 4, 1 },
  { "cc_rincpi_s2", 5, 1 },
  { "cc_rrest", 8, 1 },
  { "cc_rrest_s1", 4, 1 },
  { "cc_rsave", 8, 1 },
  { "cc_rsave_s1", 4, 1 },
  { "cc_rshliu", 7, 1 },
  { "cc_sar", 13, 1 },
  { "cc_sar_p", 38, 1 },
  { "cc_sari", 4, 1 },
  { "cc_setreg", 3, 1 },
  { "cc_settls", 55, 1 },
  { "cc_settls_s1", 46, 1 },
  { "cc_shl", 13, 1 },
  { "cc_shl_p", 38, 1 },
  { "cc_shli", 4, 1 },
  { "cc_shliu", 4, 1 },
  { "cc_shr", 13, 1 },
  { "cc_shr_p", 38, 1 },
  { "cc_shri", 4, 1 },
  { "cc_spfp", 8, 1 },
  { "cc_spfp_s1", 5, 1 },
  { "cc_spfpi", 8, 1 },
  { "cc_spfpi_s1", 4, 1 },
  { "cc_stfp_16", 9, 1 },
  { "cc_stfp_16_s1", 5, 1 },
  { "cc_stfp_32", 8, 1 },
  { "cc_stfp_32_s1", 4, 1 },
  { "cc_stfp_64", 8, 1 },
  { "cc_stfp_64_s1", 4, 1 },
  { "cc_stfp_8", 8, 1 },
  { "cc_stfp_8_s1", 4, 1 },
  { "cc_stfx_16", 9, 1 },
  { "cc_stfx_16_s1", 5, 1 },
  { "cc_stfx_32", 8, 1 },
  { "cc_stfx_32_s1", 4, 1 },
  { "cc_stfx_64", 8, 1 },
  { "cc_stfx_64_s1", 4, 1 },
  { "cc_stfx_8", 8, 1 },
  { "cc_stfx_8_s1", 4, 1 },
  { "cc_store_16", 9, 1 },
  { "cc_store_16_s1", 4, 1 },
  { "cc_store_32", 8, 1 },
  { "cc_store_32_s1", 3, 1 },
  { "cc_store_64", 8, 1 },
  { "cc_store_64_s1", 3, 1 },
  { "cc_store_8", 8, 1 },
  { "cc_store_8_s1", 3, 1 },
  { "cc_store_p", 16, 1 },
  { "cc_str_16", 4, 1 },
  { "cc_str_32", 3, 1 },
  { "cc_str_64", 3, 1 },
  { "cc_str_8", 4, 1 },
  { "cc_sub", 6, 1 },
  { "cc_sub_p", 12, 1 },
  { "cc_subpi", 7, 1 },
  { "cc_subpi_s1", 4, 1 },
  { "cc_subreg", 6, 1 },
  { "cc_swap", 3, 1 },
  { "cc_sysarg", 8, 1 },
  { "cc_sysarg_s1", 5, 1 },
  { "cc_syscall", 4, 1 },
  { "cc_text", 12, 1 },
  { "cc_toarg", 3, 1 },
  { "cc_uw", 6, 1 },
  { "cc_uwl", 3, 1 },
  { "cc_vand", 40, 1 },
  { "cc_veqb", 41, 1 },
  { "cc_veqd", 41, 1 },
  { "cc_veqw", 41, 1 },
  { "cc_vneb", 50, 1 },
  { "cc_vned", 50, 1 },
  { "cc_vnew", 50, 1 },
  { "cc_vor", 40, 1 },
  { "cc_vxor", 40, 1 },
  { "cc_wadd", 3, 1 },
  { "cc_wmul", 4, 1 },
  { "cc_wsub", 6, 1 },
  { "cc_x64_al", 6, 1 },
  { "cc_x64_callp", 8, 1 },
  { "cc_x64_entry", 2, 1 },
  { "cc_x64_fwn", 15, 1 },
  { "cc_x64_fwn_s1", 9, 1 },
  { "cc_x64_fwn_s2", 12, 1 },
  { "cc_x64_fwq", 10, 1 },
  { "cc_x64_fwx", 8, 1 },
  { "cc_x64_fwx_s1", 5, 1 },
  { "cc_x64_ldd", 10, 1 },
  { "cc_x64_ldq", 18, 1 },
  { "cc_x64_ldq_s1", 15, 1 },
  { "cc_x64_lds", 10, 1 },
  { "cc_x64_ldsl", 18, 1 },
  { "cc_x64_ldsl_s1", 15, 1 },
  { "cc_x64_ldsw", 18, 1 },
  { "cc_x64_ldsw_s1", 15, 1 },
  { "cc_x64_ldxl", 16, 1 },
  { "cc_x64_ldxl_s1", 9, 1 },
  { "cc_x64_ldxl_s2", 12, 1 },
  { "cc_x64_ldxl_s3", 13, 1 },
  { "cc_x64_ldxw", 16, 1 },
  { "cc_x64_ldxw_s1", 9, 1 },
  { "cc_x64_ldxw_s2", 12, 1 },
  { "cc_x64_ldxw_s3", 13, 1 },
  { "cc_x64_ldy", 18, 1 },
  { "cc_x64_ldz", 19, 1 },
  { "cc_x64_pd", 5, 1 },
  { "cc_x64_pf", 5, 1 },
  { "cc_x64_pushr11", 2, 1 },
  { "cc_x64_pushrdi", 2, 1 },
  { "cc_x64_rdi", 8, 1 },
  { "cc_x64_rdi_s1", 5, 1 },
  { "cc_x64_realign", 26, 1 },
  { "cc_x64_resd", 5, 1 },
  { "cc_x64_resf", 5, 1 },
  { "cc_x64_resv", 3, 1 },
  { "cc_x64_retb", 3, 1 },
  { "cc_x64_retd", 5, 1 },
  { "cc_x64_retf", 5, 1 },
  { "cc_x64_retq", 10, 1 },
  { "cc_x64_rets", 10, 1 },
  { "cc_x64_retsl", 10, 1 },
  { "cc_x64_rett", 8, 1 },
  { "cc_x64_rett2", 16, 1 },
  { "cc_x64_retx", 8, 1 },
  { "cc_x64_retx_s1", 4, 1 },
  { "cc_x64_retxl", 8, 1 },
  { "cc_x64_retxl_s1", 4, 1 },
  { "cc_x64_rety", 10, 1 },
  { "cc_x64_retz", 11, 1 },
  { "cc_x64_room", 8, 1 },
  { "cc_x64_room_s1", 5, 1 },
  { "cc_x64_rstq", 10, 1 },
  { "cc_x64_rsts", 10, 1 },
  { "cc_x64_rstsl", 10, 1 },
  { "cc_x64_rstt", 8, 1 },
  { "cc_x64_rstt2", 16, 1 },
  { "cc_x64_rstx", 8, 1 },
  { "cc_x64_rstx_s1", 4, 1 },
  { "cc_x64_rstxl", 8, 1 },
  { "cc_x64_rstxl_s1", 4, 1 },
  { "cc_x64_rsty", 10, 1 },
  { "cc_x64_rstz", 11, 1 },
  { "cc_x64_save", 135, 1 },
  { "cc_x64_save_s1", 116, 1 },
  { "cc_x64_savey", 87, 1 },
  { "cc_x64_savez", 95, 1 },
  { "cc_x64_stk", 16, 1 },
  { "cc_x64_stk_s1", 10, 1 },
  { "cc_x64_stk_s2", 13, 1 },
  { "cc_x64_stk_s3", 13, 1 },
  { "cc_x64_stkw", 24, 1 },
  { "cc_x64_vam", 27, 1 },
  { "cc_x64_vam16", 41, 1 },
  { "cc_x64_vam16_s1", 23, 1 },
  { "cc_x64_vam16_s2", 27, 1 },
  { "cc_x64_vam_s1", 15, 1 },
  { "cc_x64_vam_s2", 19, 1 },
  { "cc_x64_vas1", 24, 1 },
  { "cc_x64_vas1_s1", 15, 1 },
  { "cc_x64_vas2", 32, 1 },
  { "cc_x64_vas2_s1", 16, 1 },
  { "cc_x64_vas2_s2", 20, 1 },
  { "cc_x64_vas2_s3", 20, 1 },
  { "cc_x64_vav", 73, 1 },
  { "cc_x64_vav16", 87, 1 },
  { "cc_x64_vax", 73, 1 },
  { "cc_x64_vax16", 87, 1 },
  { "cc_x64_vh", 16, 1 },
  { "cc_x64_vh_s1", 9, 1 },
  { "cc_x64_vh_s2", 13, 1 },
  { "cc_x64_vhl", 16, 1 },
  { "cc_x64_vhl_s1", 9, 1 },
  { "cc_x64_vhl_s2", 13, 1 },
  { "cc_xor", 3, 1 },
  { "cc_xor_p", 6, 1 },
  { "cc_xorni", 7, 1 },
  { "cc_xorni_s1", 4, 1 },
  { "cc_xorpi", 7, 1 },
  { "cc_xorpi_s1", 4, 1 },
  { "cc_zero", 17, 1 },
  { "cmpb", 3, 1 },
  { "cmpb.i", 4, 1 },
  { "cmpb.m", 8, 1 },
  { "cmpb.mi", 9, 1 },
  { "cmpb.mr", 8, 1 },
  { "cmpb.x", 8, 1 },
  { "cmpb.xi", 9, 1 },
  { "cmpb.xr", 8, 1 },
  { "cmpl", 3, 1 },
  { "cmpl.i", 7, 1 },
  { "cmpl.i8", 4, 1 },
  { "cmpl.m", 8, 1 },
  { "cmpl.mi", 12, 1 },
  { "cmpl.mi8", 9, 1 },
  { "cmpl.mr", 8, 1 },
  { "cmpl.x", 8, 1 },
  { "cmpl.xi", 12, 1 },
  { "cmpl.xi8", 9, 1 },
  { "cmpl.xr", 8, 1 },
  { "cmpq", 3, 1 },
  { "cmpq.i", 7, 1 },
  { "cmpq.i8", 4, 1 },
  { "cmpq.m", 8, 1 },
  { "cmpq.mi", 12, 1 },
  { "cmpq.mi8", 9, 1 },
  { "cmpq.mr", 8, 1 },
  { "cmpq.x", 8, 1 },
  { "cmpq.xi", 12, 1 },
  { "cmpq.xi8", 9, 1 },
  { "cmpq.xr", 8, 1 },
  { "cmpw", 4, 1 },
  { "cmpw.i", 6, 1 },
  { "cmpw.i8", 5, 1 },
  { "cmpw.m", 9, 1 },
  { "cmpw.mi", 11, 1 },
  { "cmpw.mi8", 10, 1 },
  { "cmpw.mr", 9, 1 },
  { "cmpw.x", 9, 1 },
  { "cmpw.xi", 11, 1 },
  { "cmpw.xi8", 10, 1 },
  { "cmpw.xr", 9, 1 },
  { "cqo", 2, 1 },
  { "divq", 3, 1 },
  { "divq.m", 8, 1 },
  { "divq.x", 8, 1 },
  { "idivq", 3, 1 },
  { "idivq.m", 8, 1 },
  { "idivq.x", 8, 1 },
  { "imulq", 4, 1 },
  { "imulq.1", 3, 1 },
  { "imulq.1m", 8, 1 },
  { "imulq.1x", 8, 1 },
  { "imulq.i", 7, 1 },
  { "imulq.i8", 4, 1 },
  { "imulq.m", 9, 1 },
  { "imulq.x", 9, 1 },
  { "ja", 6, 1 },
  { "ja.8", 2, 1 },
  { "jae", 6, 1 },
  { "jae.8", 2, 1 },
  { "jb", 6, 1 },
  { "jb.8", 2, 1 },
  { "jbe", 6, 1 },
  { "jbe.8", 2, 1 },
  { "jc", 6, 1 },
  { "jc.8", 2, 1 },
  { "je", 6, 1 },
  { "je.8", 2, 1 },
  { "jg", 6, 1 },
  { "jg.8", 2, 1 },
  { "jge", 6, 1 },
  { "jge.8", 2, 1 },
  { "jl", 6, 1 },
  { "jl.8", 2, 1 },
  { "jle", 6, 1 },
  { "jle.8", 2, 1 },
  { "jmp", 5, 1 },
  { "jmp.8", 2, 1 },
  { "jmp.m", 8, 1 },
  { "jmp.p", 6, 1 },
  { "jmp.r", 3, 1 },
  { "jmp.x", 8, 1 },
  { "jna", 6, 1 },
  { "jna.8", 2, 1 },
  { "jnae", 6, 1 },
  { "jnae.8", 2, 1 },
  { "jnb", 6, 1 },
  { "jnb.8", 2, 1 },
  { "jnbe", 6, 1 },
  { "jnbe.8", 2, 1 },
  { "jnc", 6, 1 },
  { "jnc.8", 2, 1 },
  { "jne", 6, 1 },
  { "jne.8", 2, 1 },
  { "jng", 6, 1 },
  { "jng.8", 2, 1 },
  { "jnge", 6, 1 },
  { "jnge.8", 2, 1 },
  { "jnl", 6, 1 },
  { "jnl.8", 2, 1 },
  { "jnle", 6, 1 },
  { "jnle.8", 2, 1 },
  { "jno", 6, 1 },
  { "jno.8", 2, 1 },
  { "jnp", 6, 1 },
  { "jnp.8", 2, 1 },
  { "jns", 6, 1 },
  { "jns.8", 2, 1 },
  { "jnz", 6, 1 },
  { "jnz.8", 2, 1 },
  { "jo", 6, 1 },
  { "jo.8", 2, 1 },
  { "jp", 6, 1 },
  { "jp.8", 2, 1 },
  { "jpe", 6, 1 },
  { "jpe.8", 2, 1 },
  { "jpo", 6, 1 },
  { "jpo.8", 2, 1 },
  { "jrcxz.8", 2, 1 },
  { "js", 6, 1 },
  { "js.8", 2, 1 },
  { "jz", 6, 1 },
  { "jz.8", 2, 1 },
  { "la", 7, 1 },
  { "leaq.m", 8, 1 },
  { "leaq.m0", 3, 1 },
  { "leaq.m8", 4, 1 },
  { "leaq.p", 7, 1 },
  { "leaq.s0", 4, 1 },
  { "leaq.s8", 5, 1 },
  { "leaq.x", 8, 1 },
  { "leaq.x0", 4, 1 },
  { "leaq.x8", 5, 1 },
  { "li", 10, 1 },
  { "li32", 7, 1 },
  { "movabsq", 10, 1 },
  { "movb", 3, 1 },
  { "movb.i", 3, 1 },
  { "movb.m", 8, 1 },
  { "movb.m0", 3, 1 },
  { "movb.m0i", 4, 1 },
  { "movb.m0r", 3, 1 },
  { "movb.m8", 4, 1 },
  { "movb.m8i", 5, 1 },
  { "movb.m8r", 4, 1 },
  { "movb.mi", 9, 1 },
  { "movb.mr", 8, 1 },
  { "movb.p", 7, 1 },
  { "movb.pr", 7, 1 },
  { "movb.s0", 4, 1 },
  { "movb.s0i", 5, 1 },
  { "movb.s0r", 4, 1 },
  { "movb.s8", 5, 1 },
  { "movb.s8i", 6, 1 },
  { "movb.s8r", 5, 1 },
  { "movb.x", 8, 1 },
  { "movb.x0", 4, 1 },
  { "movb.x0i", 5, 1 },
  { "movb.x0r", 4, 1 },
  { "movb.x8", 5, 1 },
  { "movb.x8i", 6, 1 },
  { "movb.x8r", 5, 1 },
  { "movb.xi", 9, 1 },
  { "movb.xr", 8, 1 },
  { "movl", 3, 1 },
  { "movl.i", 6, 1 },
  { "movl.m", 8, 1 },
  { "movl.m0", 3, 1 },
  { "movl.m0i", 7, 1 },
  { "movl.m0r", 3, 1 },
  { "movl.m8", 4, 1 },
  { "movl.m8i", 8, 1 },
  { "movl.m8r", 4, 1 },
  { "movl.mi", 12, 1 },
  { "movl.mr", 8, 1 },
  { "movl.p", 7, 1 },
  { "movl.pr", 7, 1 },
  { "movl.s0", 4, 1 },
  { "movl.s0i", 8, 1 },
  { "movl.s0r", 4, 1 },
  { "movl.s8", 5, 1 },
  { "movl.s8i", 9, 1 },
  { "movl.s8r", 5, 1 },
  { "movl.x", 8, 1 },
  { "movl.x0", 4, 1 },
  { "movl.x0i", 8, 1 },
  { "movl.x0r", 4, 1 },
  { "movl.x8", 5, 1 },
  { "movl.x8i", 9, 1 },
  { "movl.x8r", 5, 1 },
  { "movl.xi", 12, 1 },
  { "movl.xr", 8, 1 },
  { "movq", 3, 1 },
  { "movq.fromcr", 4, 1 },
  { "movq.fromdr", 4, 1 },
  { "movq.fromx", 5, 1 },
  { "movq.i", 7, 1 },
  { "movq.m", 8, 1 },
  { "movq.m0", 3, 1 },
  { "movq.m0i", 7, 1 },
  { "movq.m0r", 3, 1 },
  { "movq.m8", 4, 1 },
  { "movq.m8i", 8, 1 },
  { "movq.m8r", 4, 1 },
  { "movq.mi", 12, 1 },
  { "movq.mr", 8, 1 },
  { "movq.p", 7, 1 },
  { "movq.pr", 7, 1 },
  { "movq.s0", 4, 1 },
  { "movq.s0i", 8, 1 },
  { "movq.s0r", 4, 1 },
  { "movq.s8", 5, 1 },
  { "movq.s8i", 9, 1 },
  { "movq.s8r", 5, 1 },
  { "movq.tocr", 4, 1 },
  { "movq.todr", 4, 1 },
  { "movq.tox", 5, 1 },
  { "movq.x", 8, 1 },
  { "movq.x0", 4, 1 },
  { "movq.x0i", 8, 1 },
  { "movq.x0r", 4, 1 },
  { "movq.x8", 5, 1 },
  { "movq.x8i", 9, 1 },
  { "movq.x8r", 5, 1 },
  { "movq.xi", 12, 1 },
  { "movq.xr", 8, 1 },
  { "movsbq", 4, 1 },
  { "movsbq.m", 9, 1 },
  { "movsbq.m0", 4, 1 },
  { "movsbq.m8", 5, 1 },
  { "movsbq.s0", 5, 1 },
  { "movsbq.s8", 6, 1 },
  { "movsbq.x", 9, 1 },
  { "movsbq.x0", 5, 1 },
  { "movsbq.x8", 6, 1 },
  { "movslq", 3, 1 },
  { "movslq.m", 8, 1 },
  { "movslq.m0", 3, 1 },
  { "movslq.m8", 4, 1 },
  { "movslq.s0", 4, 1 },
  { "movslq.s8", 5, 1 },
  { "movslq.x", 8, 1 },
  { "movslq.x0", 4, 1 },
  { "movslq.x8", 5, 1 },
  { "movswq", 4, 1 },
  { "movswq.m", 9, 1 },
  { "movswq.m0", 4, 1 },
  { "movswq.m8", 5, 1 },
  { "movswq.s0", 5, 1 },
  { "movswq.s8", 6, 1 },
  { "movswq.x", 9, 1 },
  { "movswq.x0", 5, 1 },
  { "movswq.x8", 6, 1 },
  { "movw", 4, 1 },
  { "movw.i", 5, 1 },
  { "movw.m", 9, 1 },
  { "movw.m0", 4, 1 },
  { "movw.m0i", 6, 1 },
  { "movw.m0r", 4, 1 },
  { "movw.m8", 5, 1 },
  { "movw.m8i", 7, 1 },
  { "movw.m8r", 5, 1 },
  { "movw.mi", 11, 1 },
  { "movw.mr", 9, 1 },
  { "movw.p", 8, 1 },
  { "movw.pr", 8, 1 },
  { "movw.s0", 5, 1 },
  { "movw.s0i", 7, 1 },
  { "movw.s0r", 5, 1 },
  { "movw.s8", 6, 1 },
  { "movw.s8i", 8, 1 },
  { "movw.s8r", 6, 1 },
  { "movw.x", 9, 1 },
  { "movw.x0", 5, 1 },
  { "movw.x0i", 7, 1 },
  { "movw.x0r", 5, 1 },
  { "movw.x8", 6, 1 },
  { "movw.x8i", 8, 1 },
  { "movw.x8r", 6, 1 },
  { "movw.xi", 11, 1 },
  { "movw.xr", 9, 1 },
  { "movzbl", 4, 1 },
  { "movzbl.m", 9, 1 },
  { "movzbl.m0", 4, 1 },
  { "movzbl.m8", 5, 1 },
  { "movzbl.s0", 5, 1 },
  { "movzbl.s8", 6, 1 },
  { "movzbl.x", 9, 1 },
  { "movzbl.x0", 5, 1 },
  { "movzbl.x8", 6, 1 },
  { "movzbq", 4, 1 },
  { "movzbq.m", 9, 1 },
  { "movzbq.m0", 4, 1 },
  { "movzbq.m8", 5, 1 },
  { "movzbq.s0", 5, 1 },
  { "movzbq.s8", 6, 1 },
  { "movzbq.x", 9, 1 },
  { "movzbq.x0", 5, 1 },
  { "movzbq.x8", 6, 1 },
  { "movzwl", 4, 1 },
  { "movzwl.m", 9, 1 },
  { "movzwl.m0", 4, 1 },
  { "movzwl.m8", 5, 1 },
  { "movzwl.s0", 5, 1 },
  { "movzwl.s8", 6, 1 },
  { "movzwl.x", 9, 1 },
  { "movzwl.x0", 5, 1 },
  { "movzwl.x8", 6, 1 },
  { "movzwq", 4, 1 },
  { "movzwq.m", 9, 1 },
  { "movzwq.m0", 4, 1 },
  { "movzwq.m8", 5, 1 },
  { "movzwq.s0", 5, 1 },
  { "movzwq.s8", 6, 1 },
  { "movzwq.x", 9, 1 },
  { "movzwq.x0", 5, 1 },
  { "movzwq.x8", 6, 1 },
  { "mv", 3, 1 },
  { "negq", 3, 1 },
  { "negq.m", 8, 1 },
  { "negq.x", 8, 1 },
  { "notq", 3, 1 },
  { "notq.m", 8, 1 },
  { "notq.x", 8, 1 },
  { "orq", 3, 1 },
  { "orq.i", 7, 1 },
  { "orq.i8", 4, 1 },
  { "orq.m", 8, 1 },
  { "orq.mi", 12, 1 },
  { "orq.mi8", 9, 1 },
  { "orq.mr", 8, 1 },
  { "orq.x", 8, 1 },
  { "orq.xi", 12, 1 },
  { "orq.xi8", 9, 1 },
  { "orq.xr", 8, 1 },
  { "sarq.1", 3, 1 },
  { "sarq.cl", 3, 1 },
  { "sarq.i", 4, 1 },
  { "sarq.m1", 8, 1 },
  { "sarq.mcl", 8, 1 },
  { "sarq.mi", 9, 1 },
  { "sarq.x1", 8, 1 },
  { "sarq.xcl", 8, 1 },
  { "sarq.xi", 9, 1 },
  { "seta", 4, 1 },
  { "seta.m", 9, 1 },
  { "seta.x", 9, 1 },
  { "setae", 4, 1 },
  { "setae.m", 9, 1 },
  { "setae.x", 9, 1 },
  { "setb", 4, 1 },
  { "setb.m", 9, 1 },
  { "setb.x", 9, 1 },
  { "setbe", 4, 1 },
  { "setbe.m", 9, 1 },
  { "setbe.x", 9, 1 },
  { "setc", 4, 1 },
  { "setc.m", 9, 1 },
  { "setc.x", 9, 1 },
  { "sete", 4, 1 },
  { "sete.m", 9, 1 },
  { "sete.x", 9, 1 },
  { "setg", 4, 1 },
  { "setg.m", 9, 1 },
  { "setg.x", 9, 1 },
  { "setge", 4, 1 },
  { "setge.m", 9, 1 },
  { "setge.x", 9, 1 },
  { "setl", 4, 1 },
  { "setl.m", 9, 1 },
  { "setl.x", 9, 1 },
  { "setle", 4, 1 },
  { "setle.m", 9, 1 },
  { "setle.x", 9, 1 },
  { "setna", 4, 1 },
  { "setna.m", 9, 1 },
  { "setna.x", 9, 1 },
  { "setnae", 4, 1 },
  { "setnae.m", 9, 1 },
  { "setnae.x", 9, 1 },
  { "setnb", 4, 1 },
  { "setnb.m", 9, 1 },
  { "setnb.x", 9, 1 },
  { "setnbe", 4, 1 },
  { "setnbe.m", 9, 1 },
  { "setnbe.x", 9, 1 },
  { "setnc", 4, 1 },
  { "setnc.m", 9, 1 },
  { "setnc.x", 9, 1 },
  { "setne", 4, 1 },
  { "setne.m", 9, 1 },
  { "setne.x", 9, 1 },
  { "setng", 4, 1 },
  { "setng.m", 9, 1 },
  { "setng.x", 9, 1 },
  { "setnge", 4, 1 },
  { "setnge.m", 9, 1 },
  { "setnge.x", 9, 1 },
  { "setnl", 4, 1 },
  { "setnl.m", 9, 1 },
  { "setnl.x", 9, 1 },
  { "setnle", 4, 1 },
  { "setnle.m", 9, 1 },
  { "setnle.x", 9, 1 },
  { "setno", 4, 1 },
  { "setno.m", 9, 1 },
  { "setno.x", 9, 1 },
  { "setnp", 4, 1 },
  { "setnp.m", 9, 1 },
  { "setnp.x", 9, 1 },
  { "setns", 4, 1 },
  { "setns.m", 9, 1 },
  { "setns.x", 9, 1 },
  { "setnz", 4, 1 },
  { "setnz.m", 9, 1 },
  { "setnz.x", 9, 1 },
  { "seto", 4, 1 },
  { "seto.m", 9, 1 },
  { "seto.x", 9, 1 },
  { "setp", 4, 1 },
  { "setp.m", 9, 1 },
  { "setp.x", 9, 1 },
  { "setpe", 4, 1 },
  { "setpe.m", 9, 1 },
  { "setpe.x", 9, 1 },
  { "setpo", 4, 1 },
  { "setpo.m", 9, 1 },
  { "setpo.x", 9, 1 },
  { "sets", 4, 1 },
  { "sets.m", 9, 1 },
  { "sets.x", 9, 1 },
  { "setz", 4, 1 },
  { "setz.m", 9, 1 },
  { "setz.x", 9, 1 },
  { "shlq.1", 3, 1 },
  { "shlq.cl", 3, 1 },
  { "shlq.i", 4, 1 },
  { "shlq.m1", 8, 1 },
  { "shlq.mcl", 8, 1 },
  { "shlq.mi", 9, 1 },
  { "shlq.x1", 8, 1 },
  { "shlq.xcl", 8, 1 },
  { "shlq.xi", 9, 1 },
  { "shrq.1", 3, 1 },
  { "shrq.cl", 3, 1 },
  { "shrq.i", 4, 1 },
  { "shrq.m1", 8, 1 },
  { "shrq.mcl", 8, 1 },
  { "shrq.mi", 9, 1 },
  { "shrq.x1", 8, 1 },
  { "shrq.xcl", 8, 1 },
  { "shrq.xi", 9, 1 },
  { "subq", 3, 1 },
  { "subq.i", 7, 1 },
  { "subq.i8", 4, 1 },
  { "subq.m", 8, 1 },
  { "subq.mi", 12, 1 },
  { "subq.mi8", 9, 1 },
  { "subq.mr", 8, 1 },
  { "subq.x", 8, 1 },
  { "subq.xi", 12, 1 },
  { "subq.xi8", 9, 1 },
  { "subq.xr", 8, 1 },
  { "syscall", 2, 1 },
  { "testq", 3, 1 },
  { "testq.i", 7, 1 },
  { "testq.mi", 12, 1 },
  { "testq.mr", 8, 1 },
  { "testq.xi", 12, 1 },
  { "testq.xr", 8, 1 },
  { "xchgq", 3, 1 },
  { "xchgq.mr", 8, 1 },
  { "xchgq.xr", 8, 1 },
  { "xorl", 3, 1 },
  { "xorl.i", 7, 1 },
  { "xorl.i8", 4, 1 },
  { "xorl.m", 8, 1 },
  { "xorl.mi", 12, 1 },
  { "xorl.mi8", 9, 1 },
  { "xorl.mr", 8, 1 },
  { "xorl.x", 8, 1 },
  { "xorl.xi", 12, 1 },
  { "xorl.xi8", 9, 1 },
  { "xorl.xr", 8, 1 },
  { "xorq", 3, 1 },
  { "xorq.i", 7, 1 },
  { "xorq.i8", 4, 1 },
  { "xorq.m", 8, 1 },
  { "xorq.mi", 12, 1 },
  { "xorq.mi8", 9, 1 },
  { "xorq.mr", 8, 1 },
  { "xorq.x", 8, 1 },
  { "xorq.xi", 12, 1 },
  { "xorq.xi8", 9, 1 },
  { "xorq.xr", 8, 1 },
  { "byte", 1, 1 },
  { "dword", 8, 1 },
  { "half", 2, 1 },
  { "word", 4, 1 },
  { 0, 0, 0 } /* } sizetab */
};
static struct msz size_arm[] = {
/* sizetab arm { (tools/dev/opt/gentab.pl) */
  { "__tls_al0", 4, 1 },
  { "__tls_al1", 4, 1 },
  { "__tls_end", 4, 1 },
  { "__tls_start", 4, 1 },
  { "arel", 8, 1 },
  { "call", 4, 1 },
  { "cc_abi", 4, 1 },
  { "cc_add", 4, 1 },
  { "cc_add_p", 8, 1 },
  { "cc_addfp", 4, 1 },
  { "cc_addfp_l", 4, 1 },
  { "cc_addpi", 8, 1 },
  { "cc_addreg", 4, 1 },
  { "cc_addsl", 4, 1 },
  { "cc_addtls", 12, 1 },
  { "cc_addx", 4, 1 },
  { "cc_addx_p", 8, 1 },
  { "cc_addxd", 4, 1 },
  { "cc_alfl", 16, 1 },
  { "cc_alloca", 84, 1 },
  { "cc_alpush", 24, 1 },
  { "cc_alsync", 24, 1 },
  { "cc_and", 4, 1 },
  { "cc_and_p", 8, 1 },
  { "cc_andni", 12, 1 },
  { "cc_andpi", 8, 1 },
  { "cc_andt", 4, 1 },
  { "cc_arg", 4, 1 },
  { "cc_arg_d", 8, 1 },
  { "cc_arg_dr", 12, 1 },
  { "cc_arg_dw", 8, 1 },
  { "cc_arg_f", 4, 1 },
  { "cc_arg_fp", 4, 1 },
  { "cc_arg_fw", 8, 1 },
  { "cc_arg_w", 8, 1 },
  { "cc_argoff", 4, 1 },
  { "cc_argreg", 4, 1 },
  { "cc_arm_argdg", 8, 1 },
  { "cc_arm_argdrg", 12, 1 },
  { "cc_arm_argdwg", 8, 1 },
  { "cc_arm_argfg", 4, 1 },
  { "cc_arm_argfwg", 8, 1 },
  { "cc_arm_argg", 4, 1 },
  { "cc_arm_argwg", 8, 1 },
  { "cc_arm_base1", 12, 1 },
  { "cc_arm_basel", 12, 1 },
  { "cc_arm_callpg", 8, 1 },
  { "cc_arm_stkdg", 20, 1 },
  { "cc_arm_stkwg", 12, 1 },
  { "cc_arm_stspg", 4, 1 },
  { "cc_bool", 8, 1 },
  { "cc_bool_p", 8, 1 },
  { "cc_call", 4, 1 },
  { "cc_call_l", 28, 1 },
  { "cc_calll", 4, 1 },
  { "cc_callp", 8, 1 },
  { "cc_callp_fp", 8, 1 },
  { "cc_callt", 4, 1 },
  { "cc_cp_fp", 8, 1 },
  { "cc_ctargs", 28, 1 },
  { "cc_ctreg", 4, 1 },
  { "cc_cvt_dm_l", 20, 1 },
  { "cc_cvt_dm_lu", 20, 1 },
  { "cc_cvt_dm_p", 52, 1 },
  { "cc_cvt_dm_pu", 52, 1 },
  { "cc_cvt_dm_s", 20, 1 },
  { "cc_cvt_l_dm", 32, 1 },
  { "cc_cvt_l_s", 12, 1 },
  { "cc_cvt_lu_dm", 32, 1 },
  { "cc_cvt_lu_s", 12, 1 },
  { "cc_cvt_p_dm", 104, 1 },
  { "cc_cvt_p_s", 88, 1 },
  { "cc_cvt_pu_dm", 84, 1 },
  { "cc_cvt_pu_s", 68, 1 },
  { "cc_cvt_s_dm", 32, 1 },
  { "cc_cvt_s_l", 12, 1 },
  { "cc_cvt_s_lu", 12, 1 },
  { "cc_cvt_s_p", 92, 1 },
  { "cc_cvt_s_pu", 92, 1 },
  { "cc_div", 4, 1 },
  { "cc_div_p", 140, 1 },
  { "cc_div_pq", 172, 1 },
  { "cc_divu", 4, 1 },
  { "cc_divu_p", 88, 1 },
  { "cc_divu_pq", 120, 1 },
  { "cc_drop", 8, 1 },
  { "cc_enter", 8, 1 },
  { "cc_enter_va", 12, 1 },
  { "cc_entryoff", 4, 1 },
  { "cc_eq", 12, 1 },
  { "cc_eq_p", 16, 1 },
  { "cc_ext_i16", 4, 1 },
  { "cc_ext_i32", 0, 1 },
  { "cc_ext_i8", 4, 1 },
  { "cc_ext_lp", 4, 1 },
  { "cc_ext_lpu", 4, 1 },
  { "cc_ext_p", 4, 1 },
  { "cc_ext_pu", 4, 1 },
  { "cc_ext_u16", 4, 1 },
  { "cc_ext_u32", 0, 1 },
  { "cc_ext_u8", 4, 1 },
  { "cc_fadd_dm", 64, 1 },
  { "cc_fadd_s", 16, 1 },
  { "cc_fdiv_dm", 64, 1 },
  { "cc_fdiv_s", 16, 1 },
  { "cc_feq_dm", 64, 1 },
  { "cc_feq_s", 24, 1 },
  { "cc_fge_dm", 64, 1 },
  { "cc_fge_s", 24, 1 },
  { "cc_fgt_dm", 64, 1 },
  { "cc_fgt_s", 24, 1 },
  { "cc_fixed", 4, 1 },
  { "cc_fle_dm", 64, 1 },
  { "cc_fle_s", 24, 1 },
  { "cc_flt_dm", 64, 1 },
  { "cc_flt_s", 24, 1 },
  { "cc_fmul_dm", 64, 1 },
  { "cc_fmul_s", 16, 1 },
  { "cc_fne_dm", 64, 1 },
  { "cc_fne_s", 24, 1 },
  { "cc_fneg_dm", 40, 1 },
  { "cc_fneg_q", 20, 1 },
  { "cc_fneg_s", 12, 1 },
  { "cc_fpa", 4, 1 },
  { "cc_fpa4", 4, 1 },
  { "cc_fsub_dm", 64, 1 },
  { "cc_fsub_s", 16, 1 },
  { "cc_ge", 12, 1 },
  { "cc_ge_p", 16, 1 },
  { "cc_getreg", 4, 1 },
  { "cc_geu", 12, 1 },
  { "cc_geu_p", 16, 1 },
  { "cc_global", 8, 1 },
  { "cc_gt", 12, 1 },
  { "cc_gt_p", 16, 1 },
  { "cc_gtu", 12, 1 },
  { "cc_gtu_p", 16, 1 },
  { "cc_inv", 4, 1 },
  { "cc_inv_p", 8, 1 },
  { "cc_irel", 4, 1 },
  { "cc_jeq", 8, 1 },
  { "cc_jeq_p", 12, 1 },
  { "cc_jeq_pc", 12, 1 },
  { "cc_jeqni", 16, 1 },
  { "cc_jeqpi", 12, 1 },
  { "cc_jge", 8, 1 },
  { "cc_jge_p", 12, 1 },
  { "cc_jge_pc", 12, 1 },
  { "cc_jgeni", 16, 1 },
  { "cc_jgepi", 12, 1 },
  { "cc_jgeu", 8, 1 },
  { "cc_jgeu_p", 12, 1 },
  { "cc_jgeu_pc", 12, 1 },
  { "cc_jgeuni", 16, 1 },
  { "cc_jgeupi", 12, 1 },
  { "cc_jgt", 8, 1 },
  { "cc_jgt_p", 12, 1 },
  { "cc_jgt_pc", 12, 1 },
  { "cc_jgtni", 16, 1 },
  { "cc_jgtpi", 12, 1 },
  { "cc_jgtu", 8, 1 },
  { "cc_jgtu_p", 12, 1 },
  { "cc_jgtu_pc", 12, 1 },
  { "cc_jgtuni", 16, 1 },
  { "cc_jgtupi", 12, 1 },
  { "cc_jle", 8, 1 },
  { "cc_jle_p", 12, 1 },
  { "cc_jle_pc", 12, 1 },
  { "cc_jleni", 16, 1 },
  { "cc_jlepi", 12, 1 },
  { "cc_jleu", 8, 1 },
  { "cc_jleu_p", 12, 1 },
  { "cc_jleu_pc", 12, 1 },
  { "cc_jleuni", 16, 1 },
  { "cc_jleupi", 12, 1 },
  { "cc_jlt", 8, 1 },
  { "cc_jlt_p", 12, 1 },
  { "cc_jlt_pc", 12, 1 },
  { "cc_jltni", 16, 1 },
  { "cc_jltpi", 12, 1 },
  { "cc_jltu", 8, 1 },
  { "cc_jltu_p", 12, 1 },
  { "cc_jltu_pc", 12, 1 },
  { "cc_jltuni", 16, 1 },
  { "cc_jltupi", 12, 1 },
  { "cc_jmp", 4, 1 },
  { "cc_jne", 8, 1 },
  { "cc_jne_p", 12, 1 },
  { "cc_jne_pc", 12, 1 },
  { "cc_jneni", 16, 1 },
  { "cc_jnepi", 12, 1 },
  { "cc_jnz", 8, 1 },
  { "cc_jnz_p", 8, 1 },
  { "cc_jv", 4, 1 },
  { "cc_jz", 8, 1 },
  { "cc_jz_p", 8, 1 },
  { "cc_l", 4, 1 },
  { "cc_lddx_i16", 4, 1 },
  { "cc_lddx_i32", 4, 1 },
  { "cc_lddx_i64", 4, 1 },
  { "cc_lddx_i8", 4, 1 },
  { "cc_lddx_u16", 4, 1 },
  { "cc_lddx_u32", 4, 1 },
  { "cc_lddx_u64", 4, 1 },
  { "cc_lddx_u8", 4, 1 },
  { "cc_ldfp_i16", 4, 1 },
  { "cc_ldfp_i32", 4, 1 },
  { "cc_ldfp_i64", 4, 1 },
  { "cc_ldfp_i8", 4, 1 },
  { "cc_ldfp_p", 8, 1 },
  { "cc_ldfp_u16", 4, 1 },
  { "cc_ldfp_u32", 4, 1 },
  { "cc_ldfp_u64", 4, 1 },
  { "cc_ldfp_u8", 4, 1 },
  { "cc_ldfpl_p", 8, 1 },
  { "cc_ldfx_i16", 12, 1 },
  { "cc_ldfx_i32", 12, 1 },
  { "cc_ldfx_i64", 12, 1 },
  { "cc_ldfx_i8", 12, 1 },
  { "cc_ldfx_p", 20, 1 },
  { "cc_ldfx_u16", 12, 1 },
  { "cc_ldfx_u32", 12, 1 },
  { "cc_ldfx_u64", 12, 1 },
  { "cc_ldfx_u8", 12, 1 },
  { "cc_ldr_i16", 4, 1 },
  { "cc_ldr_i32", 4, 1 },
  { "cc_ldr_i64", 4, 1 },
  { "cc_ldr_i8", 4, 1 },
  { "cc_ldr_u16", 4, 1 },
  { "cc_ldr_u32", 4, 1 },
  { "cc_ldr_u64", 4, 1 },
  { "cc_ldr_u8", 4, 1 },
  { "cc_le", 12, 1 },
  { "cc_le_p", 16, 1 },
  { "cc_leave", 8, 1 },
  { "cc_leave_va", 16, 1 },
  { "cc_leu", 12, 1 },
  { "cc_leu_p", 16, 1 },
  { "cc_li_big", 8, 1 },
  { "cc_li_neg", 8, 1 },
  { "cc_li_neg32", 8, 1 },
  { "cc_li_p", 16, 1 },
  { "cc_li_pos", 4, 1 },
  { "cc_li_pos32", 8, 1 },
  { "cc_load_i16", 4, 1 },
  { "cc_load_i32", 4, 1 },
  { "cc_load_i64", 4, 1 },
  { "cc_load_i8", 4, 1 },
  { "cc_load_p", 8, 1 },
  { "cc_load_u16", 4, 1 },
  { "cc_load_u32", 4, 1 },
  { "cc_load_u64", 4, 1 },
  { "cc_load_u8", 4, 1 },
  { "cc_lt", 12, 1 },
  { "cc_lt_p", 16, 1 },
  { "cc_ltu", 12, 1 },
  { "cc_ltu_p", 16, 1 },
  { "cc_mul", 4, 1 },
  { "cc_mul_p", 20, 1 },
  { "cc_mulx", 4, 1 },
  { "cc_mulx_l", 4, 1 },
  { "cc_ne", 12, 1 },
  { "cc_ne_p", 16, 1 },
  { "cc_neg", 4, 1 },
  { "cc_neg_p", 8, 1 },
  { "cc_not", 8, 1 },
  { "cc_not_p", 12, 1 },
  { "cc_or", 4, 1 },
  { "cc_or_p", 8, 1 },
  { "cc_orni", 12, 1 },
  { "cc_orpi", 8, 1 },
  { "cc_param", 4, 1 },
  { "cc_param_d", 4, 1 },
  { "cc_param_dw", 4, 1 },
  { "cc_param_f", 4, 1 },
  { "cc_param_fw", 4, 1 },
  { "cc_param_p", 8, 1 },
  { "cc_pop", 4, 1 },
  { "cc_pop_p", 8, 1 },
  { "cc_ptrd1", 4, 1 },
  { "cc_ptrdiff", 8, 1 },
  { "cc_push", 4, 1 },
  { "cc_push_p", 4, 1 },
  { "cc_push_r", 4, 1 },
  { "cc_pushl", 4, 1 },
  { "cc_rem", 16, 1 },
  { "cc_rem_p", 140, 1 },
  { "cc_rem_pq", 172, 1 },
  { "cc_remu", 16, 1 },
  { "cc_remu_p", 88, 1 },
  { "cc_remu_pq", 120, 1 },
  { "cc_res_d", 16, 1 },
  { "cc_res_dr", 24, 1 },
  { "cc_res_dw", 4, 1 },
  { "cc_res_f", 4, 1 },
  { "cc_res_fw", 4, 1 },
  { "cc_res_room", 12, 1 },
  { "cc_res_v", 4, 1 },
  { "cc_res_w", 20, 1 },
  { "cc_ret_d", 4, 1 },
  { "cc_ret_dr", 8, 1 },
  { "cc_ret_dw", 4, 1 },
  { "cc_ret_f", 4, 1 },
  { "cc_ret_fw", 4, 1 },
  { "cc_ret_w", 4, 1 },
  { "cc_rrest", 4, 1 },
  { "cc_rsave", 4, 1 },
  { "cc_sar", 4, 1 },
  { "cc_sar_p", 36, 1 },
  { "cc_sari", 4, 1 },
  { "cc_setreg", 4, 1 },
  { "cc_settls", 24, 1 },
  { "cc_shl", 4, 1 },
  { "cc_shl_p", 32, 1 },
  { "cc_shli", 4, 1 },
  { "cc_shr", 4, 1 },
  { "cc_shr_p", 36, 1 },
  { "cc_shri", 4, 1 },
  { "cc_slot", 4, 1 },
  { "cc_spfp", 4, 1 },
  { "cc_spfpi", 4, 1 },
  { "cc_spfpi4", 4, 1 },
  { "cc_stfp_16", 4, 1 },
  { "cc_stfp_32", 4, 1 },
  { "cc_stfp_64", 4, 1 },
  { "cc_stfp_8", 4, 1 },
  { "cc_stfp_p", 8, 1 },
  { "cc_stfx_16", 12, 1 },
  { "cc_stfx_32", 12, 1 },
  { "cc_stfx_64", 12, 1 },
  { "cc_stfx_8", 12, 1 },
  { "cc_stfx_p", 20, 1 },
  { "cc_stk_d", 20, 1 },
  { "cc_stk_w", 12, 1 },
  { "cc_store_16", 4, 1 },
  { "cc_store_32", 4, 1 },
  { "cc_store_64", 4, 1 },
  { "cc_store_8", 4, 1 },
  { "cc_store_p", 8, 1 },
  { "cc_str_16", 4, 1 },
  { "cc_str_32", 4, 1 },
  { "cc_str_64", 4, 1 },
  { "cc_str_8", 4, 1 },
  { "cc_stsp", 4, 1 },
  { "cc_sub", 4, 1 },
  { "cc_sub_p", 8, 1 },
  { "cc_subpi", 8, 1 },
  { "cc_subreg", 4, 1 },
  { "cc_swap", 12, 1 },
  { "cc_swap_p", 24, 1 },
  { "cc_sysarg", 4, 1 },
  { "cc_syscall", 48, 1 },
  { "cc_sysreg", 4, 1 },
  { "cc_text", 8, 1 },
  { "cc_tls", 4, 1 },
  { "cc_tlsend", 4, 1 },
  { "cc_toarg", 4, 1 },
  { "cc_uw", 0, 1 },
  { "cc_uwl", 0, 1 },
  { "cc_v", 4, 1 },
  { "cc_vacount", 12, 1 },
  { "cc_vapush", 60, 1 },
  { "cc_word", 4, 1 },
  { "cc_x", 4, 1 },
  { "cc_xor", 4, 1 },
  { "cc_xor_p", 8, 1 },
  { "cc_xorni", 12, 1 },
  { "cc_xorpi", 8, 1 },
  { "cc_zero", 24, 1 },
  { "elf_base", 4, 1 },
  { "elf_header", 84, 1 },
  { "elf_header_tls", 84, 1 },
  { "from_base", 4, 1 },
  { "hi16", 4, 1 },
  { "host_name_len", 4, 1 },
  { "j", 4, 1 },
  { "la", 8, 1 },
  { "li", 8, 1 },
  { "lo16", 4, 1 },
  { "load_align", 4, 1 },
  { "load_bytes", 4, 1 },
  { "load_count", 8, 1 },
  { "load_header", 32, 1 },
  { "loads", 32, 1 },
  { "neg", 4, 1 },
  { "program_headers", 32, 1 },
  { "ret", 4, 1 },
  { "rv.add", 20, 1 },
  { "rv.addi", 32, 1 },
  { "rv.and", 20, 1 },
  { "rv.andi", 32, 1 },
  { "rv.beq", 24, 1 },
  { "rv.beqz", 12, 1 },
  { "rv.bge", 20, 1 },
  { "rv.bgeu", 20, 1 },
  { "rv.bgez", 12, 1 },
  { "rv.bgt", 20, 1 },
  { "rv.bgtu", 20, 1 },
  { "rv.ble", 20, 1 },
  { "rv.blez", 16, 1 },
  { "rv.blt", 20, 1 },
  { "rv.bltu", 20, 1 },
  { "rv.bltz", 12, 1 },
  { "rv.bne", 24, 1 },
  { "rv.bnez", 12, 1 },
  { "rv.call", 16, 1 },
  { "rv.divmod", 72, 1 },
  { "rv.divu", 12, 1 },
  { "rv.ecall", 40, 1 },
  { "rv.hi32", 4, 1 },
  { "rv.j", 4, 1 },
  { "rv.jalr", 20, 1 },
  { "rv.jitcall", 44, 1 },
  { "rv.jr", 4, 1 },
  { "rv.la", 16, 1 },
  { "rv.lbu", 24, 1 },
  { "rv.ld", 20, 1 },
  { "rv.ld2", 8, 1 },
  { "rv.ldword", 24, 1 },
  { "rv.li", 20, 1 },
  { "rv.li32", 20, 1 },
  { "rv.lo32", 8, 1 },
  { "rv.lui", 20, 1 },
  { "rv.mul", 24, 1 },
  { "rv.mv", 8, 1 },
  { "rv.neg", 16, 1 },
  { "rv.or", 20, 1 },
  { "rv.pair", 16, 1 },
  { "rv.remu", 12, 1 },
  { "rv.ret", 4, 1 },
  { "rv.s", 4, 1 },
  { "rv.sb", 20, 1 },
  { "rv.sd", 20, 1 },
  { "rv.seqz", 24, 1 },
  { "rv.sh", 8, 1 },
  { "rv.sll", 12, 1 },
  { "rv.slli", 12, 1 },
  { "rv.sllr", 28, 1 },
  { "rv.sltu", 32, 1 },
  { "rv.sra", 12, 1 },
  { "rv.srai", 12, 1 },
  { "rv.srar", 32, 1 },
  { "rv.srl", 12, 1 },
  { "rv.srli", 12, 1 },
  { "rv.srlr", 28, 1 },
  { "rv.start", 64, 1 },
  { "rv.sub", 20, 1 },
  { "rv.sx32", 8, 1 },
  { "rv.xor", 20, 1 },
  { "stack_header", 32, 1 },
  { "t.call", 4, 1 },
  { "t.j", 4, 1 },
  { "t.la", 8, 1 },
  { "t.li", 8, 1 },
  { "t.ret", 4, 1 },
  { "tls_align", 8, 1 },
  { "tls_header", 32, 1 },
  { "tls_size", 4, 1 },
  { "tprel", 16, 1 },
  { "trel", 8, 1 },
  { 0, 0, 0 } /* } sizetab */
};
static struct msz *size_cur = size_rv;
static int szix[4096];
static long long shash (char *s) { unsigned long long h = 0; while (*s) { h = h * 131 + (unsigned char) *s; s++; } return (long long) (h & 4095); }
static void sizetab_init (void)   /* the index of size_cur's names */
{
  int i = 0;
  long long h;
  while (i < 4096) szix[i++] = -1;
  i = 0;
  while (size_cur[i].name) { h = shash (size_cur[i].name); while (szix[h] >= 0) h = (h + 1) & 4095; szix[h] = i; i++; }
}
static void use_tables (int abi)   /* the target's barriers and sizes */
{
  gen_cur = abi == 2 ? gen_a64 : abi == 3 ? gen_x64 : abi == 1 ? gen_arm : gen_rv;
  size_cur = abi == 2 ? size_a64 : abi == 3 ? size_x64 : abi == 1 ? size_arm : size_rv; sizetab_init ();
}
static long long msize (char *name, int rec)   /* a macro's most bytes; ffopt's own instruction's 4 (x86_64: the table's); MBIG what is not known */
{
  long long h = shash (name);
  while (szix[h] >= 0) { if (streq (size_cur[szix[h]].name, name)) return size_cur[szix[h]].size; h = (h + 1) & 4095; }
  if (rec || cur_abi == 3 || (name[0] == 'c' && name[1] == 'c' && name[2] == '_')) return MBIG;   /* (x86_64: every size in the table) */
  return 4;
}
static int mexact (char *name)   /* the macro's size is msize's whatever its operands */
{
  long long h = shash (name);
  while (szix[h] >= 0) { if (streq (size_cur[szix[h]].name, name)) return size_cur[szix[h]].exact; h = (h + 1) & 4095; }
  return 0;
}
static long long phash (char *s) { unsigned long long h = 0; while (*s) { h = h * 31 + (unsigned char) *s; s++; } return (long long) (h & 1023); }
static int ptix[1024];
static void ptab_init (void)
{
  int i = 0;
  while (i < 1024) ptix[i++] = -1;
  i = 0;
  while (ptab[i].name) {
    long long h = phash (ptab[i].name);
    while (ptix[h] >= 0) h = (h + 1) & 1023;
    ptix[h] = i;
    i++;
  }
}
static struct pinfo *plook (char *s)
{
  long long h = phash (s);
  while (ptix[h] >= 0) {
    struct pinfo *p = &ptab[ptix[h]];
    if (streq (p->name, s)) return p->code >= P_PUSHP && !word32 ? 0 : p;   /* (arm's pairs: other targets' _p their own) */
    h = (h + 1) & 1023;
  }
  return 0;
}

/* ---- the IR */
enum {
  O_NOP, O_ROW, O_LABEL, O_JMP, O_BR, O_EXIT, O_END, O_ENTRY, O_MOV, O_LI, O_FPA, O_BIN, O_BINI, O_UN,
  O_LD, O_ST, O_LDC, O_STC, O_SYNC, O_PASS, O_FLG
};
/* O_FLG (arm's pairs, word32 only): the flags' chain of two words; a reader of the flags right after its setter
   (only instructions that keep the flags between: moves, constants, loads, stores, addresses): F_ADDS, F_SUBS d = a OP b
   and set the carry; F_ADC, F_SBC d = a OP b with it (F_ADC's b shifted where shk); F_SBCS the same and set the flags;
   F_CMP the flags of a - b; F_CMPEQ the same where they say equal (cmp.if); F_SET d = 1 where condition c holds, else 0.
   d -1: no result (lr takes it). bi: b the number bk; ai: a the number bk (k - a: rsb, rsc). An O_BR with flg: on the
   flags its setter left (sub the condition, a and b none) */
enum { F_ADDS, F_ADC, F_SUBS, F_SBC, F_SBCS, F_CMP, F_CMPEQ, F_SET };
struct ins {
  int op, sub;          /* O_LI's sub: 0 a short constant, 1 li32's, 2 a word of its own (cc_li_big), 3 (x86_64) a global's
                           address, c its cc_global's record (leaq.p: the address the record's number 1, 0 in pass 1) */
  int d, a, b;          /* registers (-1 none); O_ST: a the value, b the base; O_BR: a b compared */
  long long c;               /* the number, offset, label or cell */
  int rec, nrec;        /* O_PASS, O_ROW: its records; O_PASS's c: its depth (sp) */
  long long uses, defs, clob;  /* O_PASS: registers (masks) */
  int sp;               /* O_PASS: 1 where sp must be the code's (FP - c) */
  int cell, csz;        /* a cell's load (csz 100 + its bytes) or store (csz its bytes) made a variable's: the cell */
  int bi; long long bk;      /* O_BR (aarch64): a compared with the number bk (b -1) */
  int shk, sha;         /* O_BIN (aarch64): b shifted first (shk 1 lsl, 2 lsr, 3 asr; sha bits); O_LD with b: sha 1 b scaled */
  int mem; long long md;     /* x86_64: O_BIN, O_BR: b is the base of a word at b + md (mem 8); O_BR with b zero: a the base of
                           mem's bytes (+ 8 signed) at a + md */
  int flg, ai;          /* arm: O_BR on the flags; O_FLG's a the number bk */
  int gl;               /* O_LD, O_ST (x86_64): at a global's address + c (gl - 1 its cc_global's record; rip-relative, no base);
                           O_LD (riscv64, in gfold only): the load becomes record gl - 1 (cc_ldg_X), then V's copy */
};
static struct ins *code;
static long long ncode, ccap;
static struct ins *emit_ins (int op)
{
  struct ins *i;
  code = grow (code, &ccap, ncode + 1, (long long) sizeof (struct ins));
  i = &code[ncode++];
  zero (i, (long long) sizeof (struct ins));
  i->op = op; i->d = i->a = i->b = -1; i->rec = -1; i->cell = -1;
  return i;
}
static int nvreg;          /* virtual registers: VBASE .. VBASE + nvreg - 1 */
static int newv (void) { return VBASE + nvreg++; }
static int VV, VL, VX;     /* the stack machine's V, L, X as variables */
static int VVH, haspair;   /* arm: V's high word (r1) as a variable; the body uses a pair (its value at the exits too) */

/* ---- cells of the frame, by offset from FP */
struct cell { long long off; int size; int bad; int var; int esc; };
static struct cell *cells;
static long long ncell, cellcap;
static int *chash;
static long long chcap;
static long long hix (long long key, long long cap) { return (long long) (((unsigned long long) key * 2654435761ULL) & (unsigned long long) (cap - 1)); }
static int cell_of (long long off)
{
  long long h;
  if (chcap == 0 || ncell * 2 >= chcap) {
    long long i, n = chcap ? chcap * 2 : 1024;
    chash = alloc (n * (long long) sizeof (int));
    chcap = n;
    i = 0; while (i < n) chash[i++] = -1;
    i = 0;
    while (i < ncell) { h = hix (cells[i].off, chcap); while (chash[h] >= 0) h = (h + 1) & (chcap - 1); chash[h] = (int) i; i++; }
  }
  h = hix (off, chcap);
  while (chash[h] >= 0) { if (cells[chash[h]].off == off) return chash[h]; h = (h + 1) & (chcap - 1); }
  cells = grow (cells, &cellcap, ncell + 1, (long long) sizeof (struct cell));
  cells[ncell].off = off; cells[ncell].size = 0; cells[ncell].bad = 0; cells[ncell].var = -1; cells[ncell].esc = 0;
  chash[h] = (int) ncell;
  return (int) ncell++;
}
/* a cell's size: the most bytes an access of it takes (accesses of other sizes are checked per web, sizes_ok) */
static long long *forced;         /* offsets of cells a try found read wider than written: in memory in the next try */
static long long nforced, forcedcap;
static void cell_access (int c, int size)
{
  long long k = 0;
  if (cells[c].size < size) cells[c].size = size;
  while (k < nforced) { if (forced[k] == cells[c].off) cells[c].bad = 1; k++; }
}
static void clear_cells (void) { long long i = 0; while (i < chcap) chash[i++] = -1; ncell = 0; }

/* the locals declared (kind 8, 3): FP + lo .. FP + hi */
struct obj { long long lo, hi; };
static struct obj *objs;
static long long nobj, objcap;

/* ---- the labels of the message */
struct lab { long long num; int placed; long long depth, mindepth; int known; long long sstart, slen; int blk; int conflict, done, resets; long long rec; };
static struct lab *labs;
static long long nlab, labcap;
static int *lhash;
static long long lhcap;
static int lab_of (long long num)
{
  long long h;
  if (lhcap == 0 || nlab * 2 >= lhcap) {
    long long i, n = lhcap ? lhcap * 2 : 1024;
    lhash = alloc (n * (long long) sizeof (int));
    lhcap = n;
    i = 0; while (i < n) lhash[i++] = -1;
    i = 0;
    while (i < nlab) { h = hix (labs[i].num, lhcap); while (lhash[h] >= 0) h = (h + 1) & (lhcap - 1); lhash[h] = (int) i; i++; }
  }
  h = hix (num, lhcap);
  while (lhash[h] >= 0) { if (labs[lhash[h]].num == num) return lhash[h]; h = (h + 1) & (lhcap - 1); }
  labs = grow (labs, &labcap, nlab + 1, (long long) sizeof (struct lab));
  zero (&labs[nlab], (long long) sizeof (struct lab));
  labs[nlab].num = num; labs[nlab].blk = -1; labs[nlab].rec = -1;
  lhash[h] = (int) nlab;
  return (int) nlab++;
}
static void clear_labs (void) { long long i = 0; while (i < lhcap) lhash[i++] = -1; nlab = 0; }

/* ---- the builder's state: the depth, the pushed slots (their offsets and what is known of their values) */
#define K_NONE 0
#define K_CONST 1
#define K_FA 2
struct ab { int k; long long c; };
static struct ab aV, aL, aX;
static long long depth, maxdepth;
struct pslot { long long off; struct ab v; };
static struct pslot *sstk;      /* the pushed slots now */
static long long nss, sscap;
static struct pslot *ssave;     /* the slots at labels */
static long long nssave, ssavecap;
static long long epi;             /* the epilogue's label */
static int is_void, frames;
static int cleanups;          /* cleanups past the body: their locals' addresses taken after it */
static long long pend_args;       /* argument registers set since the last call */
static long long sys_fixed;       /* arm: the registers a system call's arguments and number are loaded into (r4..r7 callee-saved: saved) */
static int stsp_pend;             /* arm: a word stored for the callee (cc_stsp) since the last call */
static int fail;
static char *why;
static long long cur_rec, bail_rec;   /* the record build was at, and where it failed (dumps) */
static void bail (char *m) { if (!fail) { fail = 1; why = m; bail_rec = cur_rec; } }
static void ab_none (struct ab *a) { a->k = K_NONE; a->c = 0; }
static void save_slots (int l)
{
  long long i = 0;
  ssave = grow (ssave, &ssavecap, nssave + nss + 1, (long long) sizeof (struct pslot));
  labs[l].sstart = nssave; labs[l].slen = nss;
  while (i < nss) { ssave[nssave + i] = sstk[i]; ssave[nssave + i].v.k = K_NONE; i++; }
  nssave += nss;
}
static int same_slots (int l)
{
  long long i = 0;
  if (labs[l].slen != nss) return 0;
  while (i < nss) { if (ssave[labs[l].sstart + i].off != sstk[i].off) return 0; i++; }
  return 1;
}
/* a way into label l from here. The ways may differ in depth (a scope's locals left by a jump): past the label the
   depth is the C layer's own count, the one the code before the label left (a cc_spfp past a jump sets it, its code
   not run), the pushed slots those every way has (at the same offsets); a way that comes back to a label placed
   before must have its slots */
static int depth_unknown;    /* (no longer set: kept for the label's facts) */
static void jump_state (int l)
{
  if (labs[l].known) {
    if (labs[l].done) {
      long long i = 0;
      while (i < labs[l].slen && i < nss && ssave[labs[l].sstart + i].off == sstk[i].off) i++;
      if (i < labs[l].slen) bail ("a label reached again without its slots");
      return;
    }
    if (labs[l].depth != depth || !same_slots (l)) {
      long long i = 0;
      labs[l].conflict = 1;
      if (depth < labs[l].mindepth) labs[l].mindepth = depth;
      while (i < labs[l].slen && i < nss && ssave[labs[l].sstart + i].off == sstk[i].off) i++;
      labs[l].slen = i;
    }
    return;
  }
  labs[l].known = 1; labs[l].depth = depth; labs[l].mindepth = depth;
  save_slots (l);
}
static void drop_slots (void) { while (nss > 0 && sstk[nss - 1].off < -depth) nss--; }
static int is_argreg (long long r) { int k = 0; while (k < nargreg) { if (argreg[k] == r) return 1; k++; } return 0; }
static int vlx (char *s)
{
  if (!s) return -1;
  if (streq (s, "cc_v")) return VV;
  if (streq (s, "cc_l")) return VL;
  if (streq (s, "cc_x")) return VX;
  return -1;
}
static struct ab *abof (int v) { return v == VV ? &aV : v == VL ? &aL : &aX; }
static void i_mov (int dv, int av) { struct ins *i = emit_ins (O_MOV); i->d = dv; i->a = av; }
static void i_bin (int op, int dv, int av, int bv) { struct ins *i = emit_ins (O_BIN); i->sub = op; i->d = dv; i->a = av; i->b = bv; }
static void i_un (int op, int dv, int av) { struct ins *i = emit_ins (O_UN); i->sub = op; i->d = dv; i->a = av; }
static struct ins *i_flg (int op, int dv, int av, int bv) { struct ins *i = emit_ins (O_FLG); i->sub = op; i->d = dv; i->a = av; i->b = bv; return i; }
/* a cell's value into dv (size: bytes, + 8 signed); acc: the bytes of the cell this reads */
static void i_ldc (int size, int dv, long long off, int acc)
{
  struct ins *i = emit_ins (O_LDC);
  int c = cell_of (off);
  i->sub = size; i->d = dv; i->c = c;
  cell_access (c, acc);
}
static void i_stc (int size, long long off, int av)
{
  struct ins *i = emit_ins (O_STC);
  int c = cell_of (off);
  i->sub = size; i->a = av; i->c = c;
  cell_access (c, size);
}
static struct ins *i_pass (long long r, int n) { struct ins *i = emit_ins (O_PASS); i->rec = (int) r; i->nrec = n; return i; }
/* before a call: the pushed slots stored, where the callee may read them */
static void sync_slots (void)
{
  long long i = 0;
  while (i < nss) { struct ins *s = emit_ins (O_SYNC); s->c = cell_of (sstk[i].off); i++; }
}

/* a primitive passed through: V, L and X in their registers where it reads them, back where it writes them; the other
   registers it reads or writes the target's own (live in them from the primitive that set them) */
static int res2;             /* a primitive past the body may return a second word (R_RES2 used at the exits) */
static char *twin_name (char *n)   /* NAME's twin NAMEq */
{
  static char t[40];
  long long k = 0;
  while (n[k] && k < 37) { t[k] = n[k]; k++; }
  t[k++] = 'q'; t[k] = 0;
  return t;
}
static struct gen *glook (char *s)
{
  struct gen *g = gen_cur;
  while (g->name) { if (streq (g->name, s)) return g; g++; }
  return 0;
}
static void gen_pass (struct gen *g, long long r, int twin)
{
  struct ins *i;
  if (g->reads & (1LL << R_V)) i_mov (R_V, VV);
  if (g->reads & (1LL << R_L)) i_mov (R_L, VL);
  if (g->reads & (1LL << R_X)) i_mov (R_X, VX);
  if (haspair && (g->reads & (1LL << R_RES2))) i_mov (R_RES2, VVH);
  i = i_pass (r, 1);
  i->uses = g->reads; i->defs = g->writes; i->clob = g->writes; i->ai = twin;
  if (g->writes & (1LL << R_RES2)) res2 = 1;
  if (g->writes & (1LL << R_V)) { i_mov (VV, R_V); ab_none (&aV); }
  if (g->writes & (1LL << R_L)) { i_mov (VL, R_L); ab_none (&aL); }
  if (g->writes & (1LL << R_X)) { i_mov (VX, R_X); ab_none (&aX); }
  if (haspair && (g->writes & (1LL << R_RES2))) i_mov (VVH, R_RES2);
}

/* ---- the C layer's && and ||: a jz or jnz of a value just made 0 or 1 to a label whose code is only cc_bool and
   another jz or jnz goes on where that one goes (the value is the same there), or where it falls through: a label
   of ffopt's own (-1 - k, placed before the record that follows; its branches are numbers, the bytes to it) where
   all between is of a size known exactly */
static long long lab_find (long long num);
static long long nown;            /* ffopt's own labels in this message */
static long long *ownat, ownatcap;   /* the own label placed before each record, 0 none */
static int exact_rec (struct rec *x)
{
  struct pinfo *p;
  if (x->kind == 2 || x->kind == 3) return 1;
  if (x->kind != 1 && x->kind != 4) return 0;
  p = plook (rname (x));
  if (!p) return 0;
  switch (p->code) {
  case P_LI: return !streq (rname (x), "cc_li_big");
  case P_SPFP: case P_PUSH: case P_POP: case P_DROP: case P_ADDFP: case P_ADDFPL: case P_LOAD: case P_STORE: case P_LDFP:
  case P_STFP: case P_BIN: case P_ADDX: case P_MULX: case P_MULXL: case P_PTRDIFF: case P_UN: case P_UW: case P_UWL:
  case P_SWAP: case P_JZ: case P_JNZ: case P_JMP: case P_PARAM: return 1;
  }
  return 0;
}
static int is_boolrec (struct rec *x)
{
  char *n;
  if (x->kind != 1) return 0;
  n = rname (x);
  return streq (n, "cc_bool") || streq (n, "cc_not") || streq (n, "cc_eq") || streq (n, "cc_ne") || streq (n, "cc_lt")
    || streq (n, "cc_ltu") || streq (n, "cc_gt") || streq (n, "cc_gtu") || streq (n, "cc_le") || streq (n, "cc_leu")
    || streq (n, "cc_ge") || streq (n, "cc_geu");
}
/* own labels past records of a size not known exactly: tried first, and where a branch to one then is not exact
   (the final measure), the function again with strict_own (none past such records) */
static int strict_own;
static char OWN_NOT_EXACT[] = "a branch to a label of ffopt's own not exact";
static int thr_lset;          /* thread_jump went past an li into L: its value */
static long long thr_l;
static int is_lspfp (long long j)   /* record j an li into L, or cc_spfp */
{
  struct pinfo *p;
  char *t;
  if (recs[j]->kind != 1 || !(p = plook (rname (recs[j])))) return 0;
  if (p->code == P_SPFP) return 1;
  t = rstr (recs[j]);
  return p->code == P_LI && p->sub == 0 && t && vlx (t) == VL;
}
static long long thread_jump (long long r, long long target, int nonzero)   /* the label (number) the jump at record r goes to */
{
  long long q, j, k, steps = 0, lo, hi;
  struct pinfo *p;
  k = r - 1; while (k > 0 && recs[k]->kind == 3) k--;
  if (k <= 0 || !is_boolrec (recs[k])) return target;
  while (steps++ < 16) {
    long long l = lab_find (target);
    if (l < 0 || labs[l].rec < 0) return target;
    q = labs[l].rec;
    j = q + 1;
    /* (rows, labels, and sp set as the label's code starts: an li into L and cc_spfp, V as it was; L the li's value
       on the jump too, thr_l: where L is read next, as a call's count, it is one value, as before) */
    while (j < nrec && (recs[j]->kind == 3 || recs[j]->kind == 2 || is_lspfp (j))) {
      if (recs[j]->kind == 1 && plook (rname (recs[j]))->code == P_LI) { thr_lset = 1; thr_l = recs[j]->w[2]; }
      j++;
    }
    if (j < nrec && recs[j]->kind == 1 && streq (rname (recs[j]), "cc_bool")) j++;
    while (j < nrec && (recs[j]->kind == 3 || recs[j]->kind == 2)) j++;
    if (j >= nrec || recs[j]->kind != 4 || !(p = plook (rname (recs[j]))) || (p->code != P_JZ && p->code != P_JNZ)) return target;
    if ((p->code == P_JNZ) == nonzero) {
      long long l2 = lab_find (recs[j]->w[2]);
      if (l2 < 0 || labs[l2].rec < 0) return target;
      target = recs[j]->w[2];
      continue;
    }
    /* falls through past record j: to the label there if there is one, else there if all between is exact */
    { long long nx = j + 1; while (nx < nrec && recs[nx]->kind == 3) nx++; if (nx < nrec && recs[nx]->kind == 2) { target = recs[nx]->w[0]; continue; } }
    lo = r < j ? r : j; hi = r < j ? j : r;
    k = lo; while (strict_own && k <= hi && exact_rec (recs[k])) k++;
    if ((strict_own && k <= hi) || j + 1 >= nrec) return target;
    if (!ownat[j + 1]) {
      long long own;
      if (nown >= 60) return target;
      own = -1 - nown++;
      ownat[j + 1] = own;
      labs[lab_of (own)].placed = 1;
    }
    return ownat[j + 1];
  }
  return target;
}

/* the globals' addresses made since the last label (cc_global's record, its variable): the same record again
   (its number 2 the global's node where number 3 is 5614165, gaddr's: s5win.pl; the address itself is 0 in pass 1) */
static struct { long long rec; int v; } gcse[32];
static int ngcse;
static int rec_same (struct rec *x, struct rec *y)
{
  long long j = 0;
  if (x->kind != y->kind || x->nbytes != y->nbytes) return 0;
  while (j < 8) { if (x->w[j] != y->w[j] && j != 2) return 0; j++; }
  j = 0; while (j < x->nbytes) { if (x->bytes[j] != y->bytes[j]) return 0; j++; }
  return 1;
}
/* a label placed: the depth and the slots the ways in have */
static void place_label (long long num)
{
  int l = lab_of (num);
  struct ins *i;
  /* reached only by jumps still to come (a loop's head past the jump to its test): the depth and the slots before the last jump, checked at those jumps */
  jump_state (l);
  ngcse = 0;
  depth_unknown = 0;   /* depth: as the code before left it */
  labs[l].done = 1;
  nss = labs[l].slen;
  sstk = grow (sstk, &sscap, nss + 1, (long long) sizeof (struct pslot));
  { long long k = 0; while (k < nss) { sstk[k] = ssave[labs[l].sstart + k]; k++; } }
  ab_none (&aV); ab_none (&aL); ab_none (&aX);
  i = emit_ins (O_LABEL); i->c = num;
  i->uses = labs[l].mindepth;   /* sp is at least this far below FP on every way in */
}
/* the records of a whole body as IR; 0 where it cannot be (fail, why) */
static int build (void)
{
  long long r = 0;
  int reach = 1;
  ncode = 0; nvreg = 0; nss = 0; nssave = 0; nobj = 0; pend_args = 0; sys_fixed = 0; stsp_pend = 0; cleanups = 0; res2 = 0; depth_unknown = 0; ngcse = 0; nown = 0;
  clear_cells (); clear_labs ();
  VV = newv (); VL = newv (); VX = newv (); VVH = word32 ? newv () : -1;
  haspair = 0;
  if (word32) {   /* (a pair's name: _p, _pu, _lp, _lpu at its end, or _p_ / _pu_ within) */
    long long k = 0;
    while (k < nrec && !haspair) {
      if (recs[k]->kind == 1 || recs[k]->kind == 4) {
        char *n = rname (recs[k]); long long m = 0;
        while (n[m]) m++;
        if ((m > 2 && n[m-2] == '_' && n[m-1] == 'p') || (m > 3 && (streq (n + m - 3, "_pu") || streq (n + m - 3, "_lp")))
            || (m > 4 && streq (n + m - 4, "_lpu"))) haspair = 1;
        else { long long q = 0; while (n[q]) { if (n[q] == '_' && n[q+1] == 'p' && (n[q+2] == '_' || (n[q+2] == 'u' && n[q+3] == '_'))) haspair = 1; q++; } }
      }
      k++;
    }
    if (haspair) res2 = 1;
  }
  ab_none (&aV); ab_none (&aL); ab_none (&aX);
  while (r < nrec) {
    if (recs[r]->kind == 2) {
      int l = lab_of (recs[r]->w[0]);
      long long j = r + 1;
      labs[l].placed = 1;
      labs[l].rec = r;
      /* the label's code sets sp first (constants, then cc_spfp): the depths the ways in have do not matter */
      while (j < nrec && (recs[j]->kind == 3 || (recs[j]->kind == 8 && recs[j]->w[0] == 3)
                          || (recs[j]->kind == 1 && rname (recs[j])[0] == 'c' && rname (recs[j])[1] == 'c' && rname (recs[j])[2] == '_'
                              && rname (recs[j])[3] == 'l' && rname (recs[j])[4] == 'i' && rname (recs[j])[5] == '_'))) j++;
      if (j < nrec && recs[j]->kind == 1 && streq (rname (recs[j]), "cc_spfp")) labs[l].resets = 1;
    }
    r++;
  }
  ownat = grow (ownat, &ownatcap, nrec + 1, 8);
  { long long k = 0; while (k <= nrec) ownat[k++] = 0; }
  /* sp where the body starts: at FP (riscv64's prologue ends with mv sp s0); the C layer's depth (the frame it counts) is the least frame */
  depth = 0; maxdepth = recs[0]->w[1];
  epi = recs[0]->w[2];
  emit_ins (O_ENTRY);
  i_mov (VV, R_V); i_mov (VL, R_L); i_mov (VX, R_X);   /* as the caller left them (L: a variadic call's count) */
  if (haspair) i_mov (VVH, R_RES2);
  r = 1;
  while (r < nrec && !fail) {
    struct rec *rc = recs[r];
    struct pinfo *p;
    long long a2, a3;
    int dv;
    cur_rec = r;
    if (ownat[r] && !labs[lab_of (ownat[r])].done) { place_label (ownat[r]); reach = 1; }
    if (rc->kind == 8) {
      if (rc->w[0] == 3) {
        objs = grow (objs, &objcap, nobj + 1, (long long) sizeof (struct obj));
        objs[nobj].lo = -rc->w[1]; objs[nobj].hi = -rc->w[1] + rc->w[2]; nobj++;
      } else if (rc->w[0] == 4) {
        if (r != nrec - 1) bail ("the body's end before its last record");
        cleanups = rc->w[1] != 0;
        if (reach) { if (!is_void) { i_mov (R_V, VV); if (haspair) i_mov (R_RES2, VVH); } emit_ins (O_END); }
        else emit_ins (O_NOP);
      } else bail ("facts of an unknown kind");
      r++; continue;
    }
    if (rc->kind == 3) { struct ins *i = emit_ins (O_ROW); i->rec = (int) r; r++; continue; }
    if (rc->kind == 2) { place_label (rc->w[0]); reach = 1; r++; continue; }
    if (rc->kind != 1 && rc->kind != 4) { bail ("bytes outside cc_text"); break; }
    p = plook (rname (rc));
    if (!p) {
      struct gen *g = glook (rname (rc));
      if (!g || rc->kind != 1) { bail (rname (rc)); break; }
      if (!reach) { r++; continue; }
      /* arm's 64-bit divisions as -O makes them (optdq.pl): their twin, udiv where both high words are 0 */
      { char *n = rname (rc); struct gen *t = 0;
        if (word32 && (streq (n, "cc_divu_p") || streq (n, "cc_remu_p") || streq (n, "cc_div_p") || streq (n, "cc_rem_p"))) t = glook (twin_name (n));
        if (t) { gen_pass (t, r, 1); r++; continue; } }
      gen_pass (g, r, 0);
      r++; continue;
    }
    if (!reach) {   /* past a jump, before a label: it never runs (its bytes too); the C layer's count of the depth goes on */
      if (p->code == P_TEXT) r += 2;
      else if (p->code == P_LI) { int x = vlx (rstr (rc)); if (x >= 0) { abof (x)->k = K_CONST; abof (x)->c = rc->w[2]; } }
      else if (p->code == P_SPFP && aL.k == K_CONST && -aL.c >= 0) depth = -aL.c;
      else if (p->code == P_PUSH || p->code == P_PUSHL) depth += slot;
      else if (p->code == P_POP) depth -= slot;
      else if (p->code == P_PUSHP) depth += 8;
      else if (p->code == P_POPP) depth -= 8;
      else if (p->code == P_DROP) depth -= rc->w[2];
      else { ab_none (&aV); ab_none (&aL); ab_none (&aX); }
      r++; continue;
    }
    a2 = rc->w[2]; a3 = rc->w[3];
    if (depth_unknown && (p->code == P_PUSH || p->code == P_PUSHL || p->code == P_POP || p->code == P_DROP || p->code == P_SAVEX
                          || p->code == P_RVLD || p->code == P_ARG || p->code == P_SYSARG || p->code == P_SYSCALL || p->code == P_LDW
                          || p->code == P_CALL || p->code == P_PUSHP || p->code == P_POPP)) { bail ("a depth not known"); break; }
    switch (p->code) {
    case P_LI: {
      struct ins *i;
      dv = vlx (rstr (rc));
      if (dv < 0 || rc->w[1] != 2) { bail ("li into what"); break; }
      if (word32) a2 = (long long) (int) a2;   /* (32 bits: a value is its low 32 bits sign-extended) */
      i = emit_ins (O_LI); i->d = dv; i->c = a2; i->sub = p->sub;
      abof (dv)->k = K_CONST; abof (dv)->c = a2;
      break;
    }
    case P_SPFP:
      if (aL.k != K_CONST) { bail ("cc_spfp of what"); break; }
      depth = -aL.c;
      depth_unknown = 0;
      if (depth < 0) { bail ("cc_spfp above FP"); break; }
      if (depth > maxdepth) maxdepth = depth;
      drop_slots ();
      break;
    case P_PUSH: case P_PUSHL:
      depth += slot;
      if (depth > maxdepth) maxdepth = depth;
      i_stc (WB, -depth, p->code == P_PUSH ? VV : VL);
      sstk = grow (sstk, &sscap, nss + 1, (long long) sizeof (struct pslot));
      sstk[nss].off = -depth; sstk[nss].v = p->code == P_PUSH ? aV : aL; nss++;
      break;
    case P_SAVEX: {   /* the argument registers stored below sp (a variadic function's own): cells of their own, not slots */
      int k = 0;
      depth += 64;
      if (depth > maxdepth) maxdepth = depth;
      while (k < 8) { i_stc (8, -depth + 8 * k, argreg[k]); k++; }
      break;
    }
    case P_ROOM: case P_SRET: {   /* t2 = FP + X (a returned struct's room); V = FP + L */
      struct ab *x = p->code == P_ROOM ? &aX : &aL;
      struct ins *i;
      if (x->k != K_CONST) { bail ("a room's offset not known"); break; }
      i = emit_ins (O_FPA); i->d = p->code == P_ROOM ? 7 : VV; i->c = x->c;
      if (p->code == P_SRET) { aV.k = K_FA; aV.c = x->c; }
      break;
    }
    case P_GETREG:   /* V = register a2: L, X, or an argument register */
      if (a2 == R_L) i_mov (VV, VL);
      else if (a2 == R_X) i_mov (VV, VX);
      else if (a2 == R_V) ;
      else if (is_argreg (a2)) i_mov (VV, (int) a2);
      else { bail ("cc_getreg of what"); break; }
      if (a2 == R_L) aV = aL; else if (a2 == R_X) aV = aX; else if (a2 != R_V) ab_none (&aV);
      break;
    case P_VH8: {     /* [V + a2] = X = the word at FP + L */
      int t = newv ();
      struct ins *i;
      if (aL.k != K_CONST || a2 < -2048 || a2 > 2047) { bail ("cc_rv_vh8 of what"); break; }
      i_ldc (8, t, aL.c, 8);
      i = emit_ins (O_ST); i->sub = 8; i->a = t; i->b = VV; i->c = a2;
      i_mov (VX, t); ab_none (&aX);
      break;
    }
    case P_RST8: {    /* [t2 + a3] = register a2 (a returned struct's words into its room) */
      struct ins *i;
      if (a2 < 10 || a2 > 17 || a3 < -2048 || a3 > 2047) { bail ("cc_rv_rst8 of what"); break; }
      i = emit_ins (O_ST); i->sub = 8; i->a = (int) a2; i->b = 7; i->c = a3;
      break;
    }
    case P_LDW: {     /* argument register r = [[sp + s] + k] */
      int t = newv ();
      struct ins *i;
      if (a2 < 10 || a2 > 17 || a3 < 0 || (a3 & 7) || -depth + a3 >= 0 || rc->w[4] < -2048 || rc->w[4] > 2047) { bail ("cc_rv_ldw of what"); break; }
      i_ldc (8, t, -depth + a3, 8);
      i = emit_ins (O_LD); i->sub = 8; i->d = (int) a2; i->a = t; i->c = rc->w[4];
      pend_args |= 1LL << a2;
      break;
    }
    case P_POP:
      if (nss == 0 || sstk[nss - 1].off != -depth) { bail ("cc_pop of no push"); break; }
      i_ldc (WLD, VL, -depth, WB);
      aL = sstk[nss - 1].v;
      nss--;
      depth -= slot;
      break;
    case P_PUSHP:   /* push {r0, r1}: V at the lower address */
      depth += 8;
      if (depth > maxdepth) maxdepth = depth;
      i_stc (4, -depth, VV); i_stc (4, -depth + 4, VVH);
      sstk = grow (sstk, &sscap, nss + 2, (long long) sizeof (struct pslot));
      sstk[nss].off = -depth + 4; ab_none (&sstk[nss].v); nss++;
      sstk[nss].off = -depth; sstk[nss].v = aV; nss++;
      break;
    case P_POPP:    /* L = [sp], X = [sp + 4] */
      if (nss < 2 || sstk[nss - 1].off != -depth || sstk[nss - 2].off != -depth + 4) { bail ("cc_pop_p of no push"); break; }
      i_ldc (12, VL, -depth, 4); i_ldc (12, VX, -depth + 4, 4);
      aL = sstk[nss - 1].v; ab_none (&aX);
      nss -= 2;
      depth -= 8;
      break;
    case P_LOADP:   /* V:VVH = [V], [V + 4] */
      if (aV.k == K_FA) { i_ldc (12, VVH, aV.c + 4, 4); i_ldc (12, VV, aV.c, 4); }
      else {
        struct ins *i = emit_ins (O_LD); i->sub = 12; i->d = VVH; i->a = VV; i->c = 4;
        i = emit_ins (O_LD); i->sub = 12; i->d = VV; i->a = VV; i->c = 0;
      }
      ab_none (&aV);
      break;
    case P_STOREP:  /* [L], [L + 4] = V:VVH */
      if (aL.k == K_FA) { i_stc (4, aL.c, VV); i_stc (4, aL.c + 4, VVH); }
      else {
        struct ins *i = emit_ins (O_ST); i->sub = 4; i->a = VV; i->b = VL; i->c = 0;
        i = emit_ins (O_ST); i->sub = 4; i->a = VVH; i->b = VL; i->c = 4;
      }
      break;
    case P_PARAMP:
      if (a2 < 0 || a2 + 1 >= nargreg) { bail ("cc_param_p of what"); break; }
      i_mov (VV, argreg[a2]); i_mov (VVH, argreg[a2 + 1]);
      ab_none (&aV);
      break;
    case P_EXTP: {  /* the high word: V's or L's sign (sub 0, 2) or 0 (1, 3) */
      struct ins *i;
      int h = p->sub < 2 ? VVH : VX;
      if (p->sub & 1) { i = emit_ins (O_LI); i->d = h; i->c = 0; }
      else { int t = newv (); i = emit_ins (O_LI); i->d = t; i->c = 31; i_bin (B_SAR, h, p->sub < 2 ? VV : VL, t); }
      if (p->sub >= 2) ab_none (&aX);
      break;
    }
    case P_LOGP:
      i_bin (p->sub, VV, VL, VV); i_bin (p->sub, VVH, VX, VVH);
      ab_none (&aV);
      break;
    case P_JZP: case P_JNZP: {   /* a pair 0 or not: V | VVH */
      int l, t;
      struct ins *i;
      if (rc->kind != 4) { bail ("a jump without its label"); break; }
      l = lab_of (a2);
      if (!labs[l].placed) { bail ("a jump out of the body"); break; }
      t = newv (); i_bin (B_OR, t, VV, VVH);
      jump_state (l);
      i = emit_ins (O_BR); i->sub = p->code == P_JZP ? B_EQ : B_NE; i->a = t; i->b = R_ZERO; i->c = a2;
      break;
    }
    case P_LIP: {   /* V = the pair lo, hi */
      struct ins *i = emit_ins (O_LI); i->d = VV; i->c = (long long) (int) a2;
      i = emit_ins (O_LI); i->d = VVH; i->c = (long long) (int) a3;
      ab_none (&aV);
      break;
    }
    case P_ARITHP:   /* V = L + V, L - V: the low words' carry into the high words' */
      i_flg (p->sub == B_ADD ? F_ADDS : F_SUBS, VV, VL, VV); i_flg (p->sub == B_ADD ? F_ADC : F_SBC, VVH, VX, VVH);
      ab_none (&aV);
      break;
    case P_ADDXP: {   /* V += X, X a word with its sign */
      struct ins *i;
      i_flg (F_ADDS, VV, VV, VX); i = i_flg (F_ADC, VVH, VVH, VX); i->shk = 3; i->sha = 31;
      ab_none (&aV);
      break;
    }
    case P_CMPP:   /* V = L op V (1 or 0): the signed ones by L - V's flags (lt, ge), gt and le the other way round; the
                      others the high words' compare, then the low words' where those are equal */
      if (p->sub == B_LT || p->sub == B_GE) { i_flg (F_CMP, -1, VL, VV); i_flg (F_SBCS, -1, VX, VVH); }
      else if (p->sub == B_GT || p->sub == B_LE) { i_flg (F_CMP, -1, VV, VL); i_flg (F_SBCS, -1, VVH, VX); }
      else { i_flg (F_CMP, -1, VX, VVH); i_flg (F_CMPEQ, -1, VL, VV); }
      i_flg (F_SET, VV, -1, -1)->c = p->sub == B_GT ? B_LT : p->sub == B_LE ? B_GE : p->sub;
      ab_none (&aV);
      break;
    case P_NEGP: i_flg (F_SUBS, VV, R_ZERO, VV); i_flg (F_SBC, VVH, R_ZERO, VVH); ab_none (&aV); break;
    case P_INVP: i_un (U_INV, VV, VV); i_un (U_INV, VVH, VVH); ab_none (&aV); break;
    case P_BOOLP: { int t = newv (); i_bin (B_OR, t, VV, VVH); i_un (p->sub ? U_NOT : U_BOOL, VV, t); ab_none (&aV); break; }
    case P_SWAPP: {
      int t = newv (), u = newv ();
      struct ab x = aV;
      i_mov (t, VV); i_mov (VV, VL); i_mov (VL, t); i_mov (u, VVH); i_mov (VVH, VX); i_mov (VX, u);
      aV = aL; aL = x; ab_none (&aX);
      break;
    }
    case P_DROP:   /* a negative one makes room (an odd count of pushed arguments kept 16-aligned) */
      depth -= a2;
      if (depth > maxdepth) maxdepth = depth;
      if (depth < 0) { bail ("cc_drop above FP"); break; }
      drop_slots ();
      break;
    case P_ADDFP: case P_ADDFPL:
      dv = p->code == P_ADDFP ? VV : VL;
      if (abof (dv)->k == K_CONST) {
        struct ins *i = emit_ins (O_FPA);
        i->d = dv; i->c = abof (dv)->c;
        abof (dv)->k = K_FA;
      } else bail ("cc_addfp of an offset not known");
      break;
    case P_LOAD: {   /* (32 bits: a word's load and a u32's the same ldr) */
      int sz = word32 && (p->sub == 8 || p->sub == 4) ? 12 : p->sub;
      if (aV.k == K_FA) i_ldc (sz, VV, aV.c, sz & 7 ? sz & 7 : 8);
      else { struct ins *i = emit_ins (O_LD); i->sub = sz; i->d = VV; i->a = VV; i->c = 0; }
      ab_none (&aV);
      break;
    }
    case P_STORE: {
      int sz = word32 && p->sub == 8 ? 4 : p->sub;
      if (aL.k == K_FA) i_stc (sz, aL.c, VV);
      else { struct ins *i = emit_ins (O_ST); i->sub = sz; i->a = VV; i->b = VL; i->c = 0; }
      break;
    }
    case P_LDFP: {
      int sz = word32 && (p->sub == 8 || p->sub == 4) ? 12 : p->sub;
      i_ldc (sz, VV, a2, sz & 7 ? sz & 7 : 8);
      ab_none (&aV);
      break;
    }
    case P_STFP:
      i_stc (word32 && p->sub == 8 ? 4 : p->sub, a2, VV);
      break;
    case P_BIN:
      i_bin (p->sub, VV, VL, VV);
      if (p->sub == B_ADD && aL.k == K_FA && aV.k == K_CONST) { aV.k = K_FA; aV.c += aL.c; }
      else if (p->sub == B_ADD && aV.k == K_FA && aL.k == K_CONST) aV.c += aL.c;
      else if (p->sub == B_SUB && aL.k == K_FA && aV.k == K_CONST) { aV.k = K_FA; aV.c = aL.c - aV.c; }
      else ab_none (&aV);
      break;
    case P_ADDX:
      i_bin (B_ADD, VV, VV, VX);
      if (aV.k == K_FA && aX.k == K_CONST) aV.c += aX.c; else ab_none (&aV);
      break;
    case P_MULX: i_bin (B_MUL, VV, VV, VX); ab_none (&aV); break;
    case P_MULXL: i_bin (B_MUL, VL, VL, VX); ab_none (&aL); break;
    case P_PTRDIFF: i_bin (B_SUB, VV, VL, VV); i_bin (B_DIV, VV, VV, VX); ab_none (&aV); break;
    case P_UN:
      if (word32 && (p->sub == U_I32 || p->sub == U_U32)) break;   /* (32 bits: the value itself) */
      i_un (p->sub, VV, VV); ab_none (&aV); break;
    case P_UW: if (word32) break; i_un (U_U32, VV, VV); i_un (U_U32, VL, VL); ab_none (&aV); ab_none (&aL); break;
    case P_UWL: if (word32) break; i_un (U_U32, VL, VL); ab_none (&aL); break;
    case P_SWAP: {
      int t = newv ();
      struct ab x = aV;
      i_mov (t, VV); i_mov (VV, VL); i_mov (VL, t); i_mov (VX, t);
      aV = aL; aL = x; aX = x;
      break;
    }
    case P_JZ: case P_JNZ: case P_JMP: {
      int l;
      struct ins *i;
      if (rc->kind != 4) { bail ("a jump without its label"); break; }
      l = lab_of (a2);
      if (!labs[l].placed) {
        if (a2 != epi || p->code != P_JMP) { bail ("a jump out of the body"); break; }
        if (!is_void) { i_mov (R_V, VV); if (haspair) i_mov (R_RES2, VVH); }
        i = emit_ins (O_EXIT); i->c = a2;
        reach = 0;
        break;
      }
      thr_lset = 0;
      if (p->code != P_JMP) { long long t0 = a2; a2 = thread_jump (r, a2, p->code == P_JNZ); l = lab_of (a2); if (a2 == t0) thr_lset = 0; }
      if (thr_lset) { struct ins *li = emit_ins (O_LI); li->d = VL; li->c = thr_l; ab_none (&aL); }
      jump_state (l);
      if (p->code == P_JMP) { i = emit_ins (O_JMP); i->c = a2; reach = 0; }
      else {
        long long q = r + 1;
        i = emit_ins (O_BR); i->sub = p->code == P_JZ ? B_EQ : B_NE; i->a = VV; i->b = R_ZERO; i->c = a2;
        /* where it falls through to the code of && or || (a label, cc_bool, a jz or jnz), the value known: on, as the
           jump goes on */
        while (q < nrec && recs[q]->kind == 3) q++;
        if (q < nrec && recs[q]->kind == 2) {
          long long ft;
          thr_lset = 0;
          ft = thread_jump (r, recs[q]->w[0], p->code == P_JZ);
          if (ft != recs[q]->w[0]) {
            if (thr_lset) { i = emit_ins (O_LI); i->d = VL; i->c = thr_l; ab_none (&aL); }
            jump_state (lab_of (ft)); i = emit_ins (O_JMP); i->c = ft; reach = 0;
          }
        }
      }
      break;
    }
    case P_PARAM:
      if (a2 < 0 || a2 >= nargreg) { bail ("cc_param of what"); break; }
      i_mov (VV, argreg[a2]);
      ab_none (&aV);
      break;
    case P_CALL: {   /* L passed too: a variadic callee's count of extra arguments (va_arg_pack_len) */
      struct ins *i;
      /* (arm: the words a callee reads on the stack are cc_stsp's, in memory; cc_callp's pointer a slot) */
      if (!word32 || streq (rname (rc), "cc_callp")) sync_slots ();
      i_mov (R_L, VL);
      /* V too where no argument was put in its register: a struct's room for the result (cc_rv_sret) */
      if (!(pend_args & (1LL << R_V))) i_mov (R_V, VV);
      i = i_pass (r, 1);
      i->uses = pend_args | (1LL << R_L) | (1LL << R_V); i->defs = (1LL << R_V) | (1LL << R_RES2); i->clob = CALLER; i->sp = 1; i->c = depth;
      /* (arm: a callee that reads no word on the stack is called where sp is, at home: 8-aligned) */
      if (word32 && !stsp_pend && !streq (rname (rc), "cc_callp")) i->sp = 2;
      pend_args = 0; stsp_pend = 0;
      i_mov (VV, R_V);
      if (haspair) i_mov (VVH, R_RES2);
      ab_none (&aV); ab_none (&aL); ab_none (&aX);
      if (GKILL) ngcse = 0;   /* (a global's address again after a call: made again, never kept across the call) */
      break;
    }
    case P_GLOBAL: {   /* an address: the same cc_global again since the last label is a copy of the first's */
      struct ins *i;
      long long g = 0;
      while (g < ngcse && !(rc->w[4] == 5614165 && rec_same (recs[gcse[g].rec], rc))) g++;
      if (g < ngcse) { i_mov (VV, gcse[g].v); ab_none (&aV); break; }
      if (cur_abi == 3) {   /* x86_64: leaq.p into any register (O_LI 3: rematerialised as a constant is) */
        int v = newv ();
        i = emit_ins (O_LI); i->d = v; i->sub = 3; i->c = r;
        if (ngcse < 32) { gcse[ngcse].rec = r; gcse[ngcse].v = v; ngcse++; }
        i_mov (VV, v); ab_none (&aV);
        break;
      }
      i = i_pass (r, 1);
      i->defs = 1LL << R_V; i->clob = 1LL << R_V;
      if (ngcse < 32) {
        gcse[ngcse].rec = r; gcse[ngcse].v = newv ();
        i_mov (gcse[ngcse].v, R_V); i_mov (VV, gcse[ngcse].v); ngcse++;
      } else i_mov (VV, R_V);
      ab_none (&aV);
      break;
    }
    case P_TEXT: {
      struct ins *i;
      if (r + 2 >= nrec || recs[r + 1]->kind != 5 || recs[r + 2]->kind != 6) { bail ("cc_text without its bytes"); break; }
      i = i_pass (r, 3);
      i->defs = 1LL << R_V; i->clob = 1LL << R_V;
      i_mov (VV, R_V);
      ab_none (&aV);
      r += 2;
      break;
    }
    case P_STSP: {   /* arm: [sp + a2] = V (an argument past the registers'; r0 where cc_arg put one there): a store to the
                        memory there, no cell's (the callee reads it; a slot at that place elsewhere may be a variable) */
      struct ins *i;
      if (a2 < 0 || (a2 & (WB - 1)) || -depth + a2 >= 0) { bail ("cc_stsp at an odd place"); break; }
      i = emit_ins (O_ST); i->sub = WB; i->a = pend_args & (1LL << R_V) ? R_V : VV; i->b = R_FP; i->c = -depth + a2;
      stsp_pend = 1;
      break;
    }
    case P_RVLD: case P_ARG: case P_SYSARG: {
      int reg;
      if (p->code == P_RVLD) {
        if (a2 < 10 || a2 > 17) { bail ("cc_rv_ld of what"); break; }
        reg = (int) a2;
      } else {
        if (a2 < 0 || a2 >= (p->code == P_SYSARG && word32 ? 7 : nargreg)) { bail ("cc_arg of what"); break; }   /* (arm: a system call's r0..r6) */
        reg = p->code == P_ARG ? argreg[a2] : sysreg[a2];
      }
      if (a3 < 0 || (a3 & (WB - 1)) || -depth + a3 >= 0) { bail ("an argument read at an odd place"); break; }
      i_ldc (p->sub == 8 ? WLD : p->sub, reg, -depth + a3, WB);
      pend_args |= 1LL << reg;
      if (p->code == P_SYSARG) sys_fixed |= 1LL << reg;
      break;
    }
    case P_SYSCALL: {
      struct ins *i;
      if (nss == 0 || sstk[nss - 1].off != -depth) { bail ("cc_syscall of no push"); break; }
      i_ldc (WLD, R_SYSNO, -depth, WB);
      sys_fixed |= 1LL << R_SYSNO;
      nss--;
      depth -= slot;
      i = i_pass (r, 1);
      i->sub = 1;   /* the system call alone: its number popped above */
      i->uses = pend_args | (1LL << R_SYSNO); i->defs = 1LL << R_V; i->clob = (1LL << R_V) | SYSCLOB;
      pend_args = 0;
      i_mov (VV, R_V);
      ab_none (&aV);
      break;
    }
    case P_ZERO: {
      struct ins *i;
      i_mov (R_L, VL); i_mov (R_X, VX);
      i = i_pass (r, 1);
      i->uses = (1LL << R_L) | (1LL << R_X); i->defs = (1LL << R_L) | (1LL << R_X); i->clob = i->defs;
      i_mov (VL, R_L); i_mov (VX, R_X);
      ab_none (&aL); ab_none (&aX);
      break;
    }
    default:
      bail ("a primitive not taken");
    }
    r++;
  }
  if (fail) return 0;
  if (ncode == 0 || (code[ncode - 1].op != O_END && code[ncode - 1].op != O_NOP)) { bail ("no body's end"); return 0; }
  return 1;
}

/* ---- blocks */
struct blk { long long from, to; int succ[2]; int nsucc; int loop; };
static struct blk *blks;
static long long nblk, blkcap;
static int ends_block (int op) { return op == O_JMP || op == O_BR || op == O_EXIT || op == O_END; }
/* labels no jump goes to (the C layer's && and || threaded past them): placed, but not where a block starts */
static long long *refs, refcap;
static void dead_labels (void)
{
  long long i = 0, l;
  refs = grow (refs, &refcap, nlab + 1, 8);
  l = 0; while (l < nlab) refs[l++] = 0;
  while (i < ncode) { if (code[i].op == O_BR || code[i].op == O_JMP) refs[lab_of (code[i].c)]++; i++; }
  i = 0;
  while (i < ncode) { if (code[i].op == O_LABEL) code[i].sub = refs[lab_of (code[i].c)] == 0; i++; }
}
static void find_blocks (void)
{
  long long i = 0;
  nblk = 0;
  while (i < ncode) {
    long long s = i;
    blks = grow (blks, &blkcap, nblk + 1, (long long) sizeof (struct blk));
    if (code[i].op == O_LABEL) { int l = lab_of (code[i].c); labs[l].blk = (int) nblk; }
    i++;
    while (i < ncode && !(code[i].op == O_LABEL && code[i].sub == 0) && !ends_block (code[i - 1].op)) i++;
    blks[nblk].from = s; blks[nblk].to = i; blks[nblk].nsucc = 0; blks[nblk].loop = 0;
    nblk++;
  }
  i = 0;
  while (i < nblk) {
    struct ins *last = &code[blks[i].to - 1];
    if (last->op == O_JMP || last->op == O_BR) { int l = lab_of (last->c); blks[i].succ[blks[i].nsucc++] = labs[l].blk; }
    if (last->op != O_JMP && last->op != O_EXIT && last->op != O_END && i + 1 < nblk) blks[i].succ[blks[i].nsucc++] = (int) i + 1;
    i++;
  }
  /* loops: a jump back to block h from block j: blocks h .. j are in it */
  i = 0;
  while (i < nblk) {
    int k = 0;
    while (k < blks[i].nsucc) {
      int h = blks[i].succ[k];
      if (h <= i) { long long j = h; while (j <= i) { if (blks[j].loop < 4) blks[j].loop++; j++; } }
      k++;
    }
    i++;
  }
}

/* ---- what an instruction uses and defines (uu, dd: registers) */
static int nu, nd;
static int uu[72], dd[72];
static void add_mask (int *arr, int *n, long long m) { int k = 0; while (k < NPH) { if (m & (1LL << k)) arr[(*n)++] = k; k++; } }
static void uses_defs (struct ins *i)
{
  nu = nd = 0;
  switch (i->op) {
  case O_MOV: case O_UN: case O_BINI: uu[nu++] = i->a; dd[nd++] = i->d; break;
  case O_LD: uu[nu++] = i->a; if (i->b >= 0) uu[nu++] = i->b; dd[nd++] = i->d; break;   /* (b: aarch64's index) */
  case O_LI: case O_FPA: case O_LDC: dd[nd++] = i->d; break;
  case O_BIN:
    uu[nu++] = i->a; uu[nu++] = i->b; dd[nd++] = i->d;
    if (cur_abi == 3 && i->sub >= B_SHL && i->sub <= B_SAR) dd[nd++] = 1;   /* x86_64: the count in rcx */
    if (cur_abi == 3 && i->sub >= B_DIV && i->sub <= B_REMU) { dd[nd++] = 0; dd[nd++] = 2; }   /* rdx:rax */
    break;
  case O_ST: case O_BR: uu[nu++] = i->a; uu[nu++] = i->b; break;
  case O_STC: uu[nu++] = i->a; break;
  case O_EXIT: case O_END: if (!is_void) uu[nu++] = R_V; if (res2) uu[nu++] = R_RES2; break;
  case O_ENTRY: { int k = 0; while (k < nargreg) dd[nd++] = argreg[k++]; dd[nd++] = R_L; dd[nd++] = R_X; break; }
  case O_PASS: add_mask (uu, &nu, i->uses); add_mask (dd, &nd, i->defs | i->clob); break;
  case O_FLG: if (i->a >= 0) uu[nu++] = i->a; if (i->b >= 0) uu[nu++] = i->b; if (i->d >= 0) dd[nd++] = i->d; break;
  }
  /* FP, SP and zero are no one's */
  { int k = 0, n = 0; while (k < nu) { if (uu[k] != R_FP && uu[k] != R_SP && uu[k] != R_ZERO && uu[k] >= 0) uu[n++] = uu[k]; k++; } nu = n; }
}
static int has_effect (struct ins *i)
{
  return !(i->op == O_MOV || i->op == O_LI || i->op == O_FPA || i->op == O_BIN || i->op == O_BINI || i->op == O_UN
           || i->op == O_LD || i->op == O_LDC);
}

/* ---- liveness: a set of registers per block (in, out) */
static int nreg;            /* VBASE + nvreg when it was made */
static long long words;
static unsigned long long *lin, *lout, *ltmp;
static long long lcap1, lcap2, lcap3;
#define BIT(s, r) ((s)[(r) >> 6] & (1ULL << ((r) & 63)))
#define SET(s, r) ((s)[(r) >> 6] |= (1ULL << ((r) & 63)))
#define CLR(s, r) ((s)[(r) >> 6] &= ~(1ULL << ((r) & 63)))
static void liveness (void)
{
  long long b, w;
  int changed = 1;
  nreg = VBASE + nvreg;
  words = (nreg + 63) >> 6;
  lin = grow (lin, &lcap1, nblk * words + 1, 8);
  lout = grow (lout, &lcap2, nblk * words + 1, 8);
  ltmp = grow (ltmp, &lcap3, words + 1, 8);
  zero (lin, nblk * words * 8); zero (lout, nblk * words * 8);
  while (changed) {
    changed = 0;
    b = nblk - 1;
    while (b >= 0) {
      unsigned long long *o = lout + b * words, *in = lin + b * words;
      long long i;
      int k = 0;
      while (k < blks[b].nsucc) { unsigned long long *s = lin + (long long) blks[b].succ[k] * words; w = 0; while (w < words) { o[w] |= s[w]; w++; } k++; }
      w = 0; while (w < words) { ltmp[w] = o[w]; w++; }
      i = blks[b].to - 1;
      while (i >= blks[b].from) {
        int j = 0;
        uses_defs (&code[i]);
        while (j < nd) { CLR (ltmp, dd[j]); j++; }
        j = 0; while (j < nu) { SET (ltmp, uu[j]); j++; }
        i--;
      }
      w = 0; while (w < words) { if (ltmp[w] != in[w]) { in[w] = ltmp[w]; changed = 1; } w++; }
      b--;
    }
  }
}
/* dead code: an instruction without effect whose results are dead; how many went (arm's flags' chain: a setter
   lives where its result does or a reader of its flags that lives follows) */
static long long dce (void)
{
  long long b = 0, gone = 0;
  while (b < nblk) {
    long long i = blks[b].to - 1, w;
    int fneed = 0;
    w = 0; while (w < words) { ltmp[w] = lout[b * words + w]; w++; }
    while (i >= blks[b].from) {
      struct ins *c = &code[i];
      int j = 0, live = 0;
      uses_defs (c);
      if (c->op == O_FLG) {
        int sub = c->sub, rd = sub == F_ADC || sub == F_SBC || sub == F_SBCS || sub == F_CMPEQ || sub == F_SET;
        int st = sub != F_ADC && sub != F_SBC && sub != F_SET;
        live = (c->d >= 0 && BIT (ltmp, c->d)) || (st && fneed);
        if (st) fneed = 0;
        if (!live) { c->op = O_NOP; gone++; i--; continue; }
        if (rd) fneed = 1;
      } else if (c->op == O_BR && c->flg) fneed = 1;
      else if (!has_effect (c)) {
        while (j < nd) { if (BIT (ltmp, dd[j])) live = 1; j++; }
        if (c->op == O_MOV && c->d == c->a) live = 0;
        if (!live) { c->op = O_NOP; gone++; i--; continue; }
      }
      j = 0; while (j < nd) { CLR (ltmp, dd[j]); j++; }
      j = 0; while (j < nu) { SET (ltmp, uu[j]); j++; }
      i--;
    }
    b++;
  }
  return gone;
}
static void live_dce (void) { liveness (); while (dce () > 0) liveness (); }

/* ---- cells: which become variables */
/* the cells an address of FP at a reaches (escapes): its object; outside every object, every cell outside them; 1 where one was new */
static int escape (long long a)
{
  long long k = 0, lo = 0, hi = 0;
  int inobj = 0, nw = 0;
  while (k < nobj) { if (objs[k].lo <= a && a < objs[k].hi) { lo = objs[k].lo; hi = objs[k].hi; inobj = 1; } k++; }
  k = 0;
  while (k < ncell) {
    long long co = cells[k].off;
    int hit;
    if (inobj) hit = co + cells[k].size > lo && co < hi;
    else {
      long long m = 0; int in = 0;
      while (m < nobj) { if (objs[m].lo <= co && co + cells[k].size <= objs[m].hi) in = 1; m++; }
      hit = !in;
    }
    if (hit && !cells[k].esc) { cells[k].esc = 1; nw = 1; }
    k++;
  }
  return nw;
}
static struct ins *code0;
static long long code0cap;
/* the cells that become variables: optimistic, then again without those an address that is still used after dead
   code reaches (an address only a cell's load or store used goes with them) */
static void promote (void)
{
  long long i, k, n0 = ncode;
  int nv0 = nvreg, again = 1;
  k = 0;
  while (k < ncell) {
    long long m;
    cells[k].esc = 0;
    /* cleanups the code past the body calls: every declared local stays in memory */
    if (cleanups) { m = 0; while (m < nobj) { if (cells[k].off + cells[k].size > objs[m].lo && cells[k].off < objs[m].hi) cells[k].bad = 1; m++; } }
    /* cells that overlap another */
    m = k + 1;
    while (m < ncell) {
      long long a = cells[k].off, b = cells[m].off;
      if (a < b + cells[m].size && b < a + cells[k].size) { cells[k].bad = 1; cells[m].bad = 1; }
      m++;
    }
    k++;
  }
  code0 = grow (code0, &code0cap, n0 + 1, (long long) sizeof (struct ins));
  i = 0; while (i < n0) { code0[i] = code[i]; i++; }
  while (again) {
    again = 0;
    ncode = n0; nvreg = nv0;
    i = 0; while (i < n0) { code[i] = code0[i]; i++; }
    k = 0;
    while (k < ncell) { cells[k].var = cells[k].bad || cells[k].esc ? -1 : newv (); k++; }
    i = 0;
    while (i < ncode) {
      struct ins *c = &code[i];
      if (c->op == O_LDC) {
        struct cell *e = &cells[c->c];
        if (e->var >= 0) {
          int sz = c->sub;
          c->cell = (int) c->c; c->csz = 100 + (sz & 7 ? sz & 7 : 8);
          if (sz == 8 || (word32 && sz == 12)) { c->op = O_MOV; c->a = e->var; }
          else { c->op = O_UN; c->a = e->var; c->sub = sz == 1 ? U_U8 : sz == 2 ? U_U16 : sz == 4 ? U_U32 : sz == 9 ? U_I8 : sz == 10 ? U_I16 : U_I32; }
        } else { c->op = O_LD; c->a = R_FP; c->c = e->off; }
      } else if (c->op == O_STC) {
        struct cell *e = &cells[c->c];
        if (e->var >= 0) { c->cell = (int) c->c; c->csz = c->sub; c->op = O_MOV; c->d = e->var; }
        else { c->op = O_ST; c->b = R_FP; c->c = e->off; }
      } else if (c->op == O_SYNC) {
        struct cell *e = &cells[c->c];
        if (e->var >= 0) { c->op = O_ST; c->sub = WB; c->a = e->var; c->b = R_FP; c->c = e->off; }
        else c->op = O_NOP;
      }
      i++;
    }
    live_dce ();
    i = 0;
    while (i < ncode) { if (code[i].op == O_FPA && escape (code[i].c)) again = 1; i++; }
  }
}

/* the promoted cells whose values come from before the body (incoming arguments on the stack, locals read before set): loaded after the entry */
static void entry_loads (void)
{
  long long k, n = 0, i;
  liveness ();
  k = 0;
  while (k < ncell) { if (cells[k].var >= 0 && BIT (lin, cells[k].var)) n++; k++; }
  if (n == 0) return;
  code = grow (code, &ccap, ncode + n + 1, (long long) sizeof (struct ins));
  i = ncode - 1;
  while (i >= 1) { code[i + n] = code[i]; i--; }
  ncode += n;
  i = 1;
  k = 0;
  while (k < ncell) {
    if (cells[k].var >= 0 && BIT (lin, cells[k].var)) {
      struct ins *c = &code[i++];
      zero (c, (long long) sizeof (struct ins));
      c->op = O_LD; c->sub = WLD; c->d = cells[k].var; c->a = R_FP; c->b = -1; c->c = cells[k].off; c->rec = -1;
    }
    k++;
  }
  find_blocks ();
}

/* ---- webs: within a block, a definition whose value does not leave it gets a register of its own */
static int *cur;            /* the name of each variable now */
static long long curcap;
static int *later;          /* per instruction: its definition is not the block's last of its variable */
static long long latcap;
static int *seen;
static long long seencap;
static int defreg (struct ins *c)   /* the register c defines that webs may rename, else -1 */
{
  if (c->op == O_MOV || c->op == O_UN || c->op == O_BINI || c->op == O_LD || c->op == O_LI || c->op == O_FPA || c->op == O_BIN
      || c->op == O_FLG)
    return c->d >= VBASE ? c->d : -1;
  return -1;
}
static void webs (void)
{
  long long b;
  cur = grow (cur, &curcap, nreg + 1, (long long) sizeof (int));
  later = grow (later, &latcap, ncode + 1, (long long) sizeof (int));
  seen = grow (seen, &seencap, nreg + 1, (long long) sizeof (int));
  { long long v = 0; while (v < nreg) { seen[v] = -1; cur[v] = 0; v++; } }
  b = 0;
  while (b < nblk) {
    long long i;
    unsigned long long *o = lout + b * words;
    i = blks[b].to - 1;
    while (i >= blks[b].from) {
      int dv = defreg (&code[i]);
      later[i] = 0;
      if (dv >= 0 && dv < nreg) { later[i] = seen[dv] == b; seen[dv] = (int) b; }
      i--;
    }
    i = blks[b].from;
    while (i < blks[b].to) {
      struct ins *c = &code[i];
      int dv;
      if (c->a >= VBASE && c->a < nreg) c->a = cur[c->a] ? cur[c->a] - 1 : c->a;
      if (c->b >= VBASE && c->b < nreg) c->b = cur[c->b] ? cur[c->b] - 1 : c->b;
      dv = defreg (c);
      if (dv >= 0 && dv < nreg) {
        if (later[i] || !BIT (o, dv)) { int nv = newv (); cur[dv] = nv + 1; c->d = nv; }
        else cur[dv] = 0;
      }
      i++;
    }
    { long long v = VBASE; while (v < nreg) { cur[v] = 0; v++; } }
    b++;
  }
}

/* each web of a cell read no wider than every store of it wrote (a 4-byte local and an 8-byte push at one offset at
   other times): else its cell goes to memory in the next try (0) */
static int *minst, *maxld;
static long long minstcap, maxldcap;
static int sizes_ok (void)
{
  long long i;
  int ok = 1, n = VBASE + nvreg;
  minst = grow (minst, &minstcap, n + 1, (long long) sizeof (int));
  maxld = grow (maxld, &maxldcap, n + 1, (long long) sizeof (int));
  i = 0; while (i < n) { minst[i] = 8; maxld[i] = 0; i++; }
  i = 0;
  while (i < ncode) {
    struct ins *c = &code[i];
    if (c->op != O_NOP && c->cell >= 0) {
      if (c->csz >= 100) { if (c->a >= 0 && c->a < n && c->csz - 100 > maxld[c->a]) maxld[c->a] = c->csz - 100; }
      else if (c->d >= 0 && c->d < n && c->csz < minst[c->d]) minst[c->d] = c->csz;
    }
    i++;
  }
  i = 0;
  while (i < ncode) {
    struct ins *c = &code[i];
    int v = c->op == O_NOP || c->cell < 0 ? -1 : c->csz >= 100 ? c->a : c->d;
    if (v >= 0 && v < n && maxld[v] > minst[v]) {
      forced = grow (forced, &forcedcap, nforced + 1, 8);
      forced[nforced++] = cells[c->cell].off;
      ok = 0;
    }
    i++;
  }
  return ok;
}

/* ---- local opts within each block: copies, constants into immediates, addresses into offsets, compare and branch */
static long long *kval;
static unsigned char *kis;
static int *csrc, *cver, *cmyver, *ver;
static long long kcap, kicap, c1cap, c2cap, c3cap, c4cap;
static int *usecount, *defcount;
static long long uccap, dccap;
static int fits12 (long long c) { return c >= -2048 && c < 2048; }
static void count_uses (void)
{
  long long i = 0;
  usecount = grow (usecount, &uccap, nreg + 1, (long long) sizeof (int));
  defcount = grow (defcount, &dccap, nreg + 1, (long long) sizeof (int));
  zero (usecount, (long long) (nreg + 1) * (long long) sizeof (int));
  zero (defcount, (long long) (nreg + 1) * (long long) sizeof (int));
  while (i < ncode) {
    int j = 0;
    uses_defs (&code[i]);
    while (j < nu) { if (uu[j] < nreg) usecount[uu[j]]++; j++; }
    j = 0; while (j < nd) { if (dd[j] < nreg) defcount[dd[j]]++; j++; }
    i++;
  }
}
static int copy_of (int x)
{
  int s;
  if (x < VBASE || x >= nreg) return x;
  s = csrc[x];
  if (s >= 0 && cmyver[x] == ver[x] && cver[x] == ver[s]) return s;
  return x;
}
/* x's value folded (op on constants a, b): 0 where it cannot be (a division by 0) */
static int fold_bin32 (int op, long long a, long long b, long long *r);
static int fold_bin (int op, long long a, long long b, long long *r)
{
  unsigned long long ua = (unsigned long long) a, ub = (unsigned long long) b;
  if (word32) return fold_bin32 (op, a, b, r);
  switch (op) {
  case B_ADD: *r = (long long) (ua + ub); return 1;
  case B_SUB: *r = (long long) (ua - ub); return 1;
  case B_MUL: *r = (long long) (ua * ub); return 1;
  case B_DIV: if (b == 0 || (b == -1 && a == (-9223372036854775807LL - 1))) return 0; *r = a / b; return 1;
  case B_DIVU: if (b == 0) return 0; *r = (long long) (ua / ub); return 1;
  case B_REM: if (b == 0 || b == -1) return 0; *r = a % b; return 1;
  case B_REMU: if (b == 0) return 0; *r = (long long) (ua % ub); return 1;
  case B_AND: *r = a & b; return 1;
  case B_OR: *r = a | b; return 1;
  case B_XOR: *r = a ^ b; return 1;
  case B_SHL: *r = (long long) (ua << (b & 63)); return 1;
  case B_SHR: *r = (long long) (ua >> (b & 63)); return 1;
  case B_SAR: *r = a >> (b & 63); return 1;
  case B_EQ: *r = a == b; return 1;
  case B_NE: *r = a != b; return 1;
  case B_LT: *r = a < b; return 1;
  case B_LTU: *r = ua < ub; return 1;
  case B_GT: *r = a > b; return 1;
  case B_GTU: *r = ua > ub; return 1;
  case B_LE: *r = a <= b; return 1;
  case B_LEU: *r = ua <= ub; return 1;
  case B_GE: *r = a >= b; return 1;
  case B_GEU: *r = ua >= ub; return 1;
  }
  return 0;
}
/* 32 bits (arm): the operands their low 32 bits sign-extended, the result too; no fold of a shift by 32 or more (the
   register shifts read the amount's low byte) nor of what the division does not define */
static int fold_bin32 (int op, long long a, long long b, long long *r)
{
  unsigned int ua = (unsigned int) a, ub = (unsigned int) b;
  int xa = (int) a, xb = (int) b;
  switch (op) {
  case B_ADD: *r = (long long) (int) (ua + ub); return 1;
  case B_SUB: *r = (long long) (int) (ua - ub); return 1;
  case B_MUL: *r = (long long) (int) (ua * ub); return 1;
  case B_DIV: if (xb == 0 || (xb == -1 && xa == -2147483647 - 1)) return 0; *r = (long long) (xa / xb); return 1;
  case B_DIVU: if (ub == 0) return 0; *r = (long long) (int) (ua / ub); return 1;
  case B_REM: if (xb == 0 || xb == -1) return 0; *r = (long long) (xa % xb); return 1;
  case B_REMU: if (ub == 0) return 0; *r = (long long) (int) (ua % ub); return 1;
  case B_AND: *r = (long long) (xa & xb); return 1;
  case B_OR: *r = (long long) (xa | xb); return 1;
  case B_XOR: *r = (long long) (xa ^ xb); return 1;
  case B_SHL: if (b < 0 || b > 31) return 0; *r = (long long) (int) (ua << b); return 1;
  case B_SHR: if (b < 0 || b > 31) return 0; *r = (long long) (int) (ua >> b); return 1;
  case B_SAR: if (b < 0 || b > 31) return 0; *r = (long long) (xa >> b); return 1;
  case B_EQ: *r = xa == xb; return 1;
  case B_NE: *r = xa != xb; return 1;
  case B_LT: *r = xa < xb; return 1;
  case B_LTU: *r = ua < ub; return 1;
  case B_GT: *r = xa > xb; return 1;
  case B_GTU: *r = ua > ub; return 1;
  case B_LE: *r = xa <= xb; return 1;
  case B_LEU: *r = ua <= ub; return 1;
  case B_GE: *r = xa >= xb; return 1;
  case B_GEU: *r = ua >= ub; return 1;
  }
  return 0;
}
static long long fold_un (int op, long long a)
{
  if (word32)
    switch (op) {
    case U_NEG: return (long long) (int) (0U - (unsigned int) a);
    case U_INV: return (long long) ~(int) a;
    case U_BOOL: return (int) a != 0;
    case U_NOT: return (int) a == 0;
    case U_I8: return (long long) (signed char) a;
    case U_I16: return (long long) (short) a;
    case U_U8: return a & 255;
    case U_U16: return a & 65535;
    default: return (long long) (int) a;
    }
  switch (op) {
  case U_NEG: return (long long) (0ULL - (unsigned long long) a);
  case U_INV: return ~a;
  case U_BOOL: return a != 0;
  case U_NOT: return a == 0;
  case U_I8: return (long long) (signed char) a;
  case U_I16: return (long long) (short) a;
  case U_I32: return (long long) (int) a;
  case U_U8: return a & 255;
  case U_U16: return a & 65535;
  }
  return a & 4294967295LL;
}
static int log2of (long long k) { int n = 0; if (k <= 0 || (k & (k - 1))) return -1; while (k > 1) { k >>= 1; n++; } return n; }
/* what is known of a value's upper bits: 1 its upper 32 bits zero, 2 it is the sign extension of its low 32; 4 it is 0 or 1 */
static unsigned char *ext;
static long long extcap;
static int ext_of_const (long long k) { return (k >= 0 && k <= 4294967295LL ? 1 : 0) | (k == (long long) (int) k ? 2 : 0); }
static void to_li (struct ins *c, long long k) { c->op = O_LI; c->sub = 0; c->c = k; c->a = c->b = -1; }
static void to_mov (struct ins *c, int a) { c->op = O_MOV; c->sub = 0; c->a = a; c->b = -1; c->c = 0; }
/* what the result of c is known to be (ext's bits), its operands' known as x says */
static int ext_res (struct ins *c, unsigned char *x)
{
  int e = 0;
  switch (c->op) {
  case O_LI: e = c->sub == 3 ? 0 : ext_of_const (c->c) | (c->sub == 0 && (c->c == 0 || c->c == 1) ? 4 : 0); break;   /* (3: an address, 0 in pass 1) */
  case O_MOV: e = c->a >= VBASE && c->a < nreg ? x[c->a] : 0; break;
  case O_LD: e = c->sub == 1 || c->sub == 2 ? 3 : c->sub == 4 ? 1 : c->sub == 9 || c->sub == 10 || c->sub == 12 ? 2 : 0; break;
  case O_UN:
    if (c->sub == U_U32) e = 1;
    else if (c->sub == U_BOOL || c->sub == U_NOT) e = 7;
    else if (c->sub == U_U8 || c->sub == U_U16) e = 3;
    else if (c->sub == U_I32 || c->sub == U_I8 || c->sub == U_I16) e = 2;
    break;
  case O_BIN: {
    int xa = c->a >= VBASE && c->a < nreg ? x[c->a] : 0, xb = c->b >= VBASE && c->b < nreg ? x[c->b] : c->b == R_ZERO ? 3 : 0;
    if (c->sub >= B_EQ) e = 7;
    else if (c->sub == B_OR || c->sub == B_XOR) e = xa & xb;
    else if (c->sub == B_AND) e = ((xa | xb) & 1) | (xa & xb & 2) | ((xa | xb) & 4 ? 7 : 0);
    else if (c->sub == B_SHR && (xa & 1)) e = 1;
    break;
  }
  case O_FLG: if (c->sub == F_SET) e = 7; break;
  case O_BINI: {
    int xa = c->a >= VBASE && c->a < nreg ? x[c->a] : 0;
    if (c->sub == B_AND && (c->c == 0 || c->c == 1)) e = 7;
    else if (c->sub == B_AND && c->c >= 0) e = 3 | (xa & 4);
    else if (c->sub == B_AND) e = xa;
    else if ((c->sub == B_OR || c->sub == B_XOR) && c->c >= 0) e = (c->c == 0 || c->c == 1) ? xa : xa & 3;
    else if (c->sub == B_SHR && (xa & 1)) e = 1;
    else if (c->sub == B_SHR && c->c >= 32) e = c->c > 32 ? 3 : 1;
    else if (c->sub == B_LT || c->sub == B_LTU) e = 7;
    break;
  }
  }
  return e;
}
/* facts of a whole web (global): where no path from the entry reaches a use without a def (the web is not live there),
   each use reads a value one of its defs made; what all its defs make is known everywhere: gext (ext's bits, the
   meet of its defs' results, from 7 down to a fixed point) and gk (one constant, the same LI at every def) */
static unsigned char *gext, *gk;
static long long *gkv;
static long long gecap, gkcap, gkvcap;
static void gfacts (void)
{
  long long i, v;
  int changed = 1;
  gext = grow (gext, &gecap, nreg + 1, 1);
  gk = grow (gk, &gkcap, nreg + 1, 1);
  gkv = grow (gkv, &gkvcap, nreg + 1, 8);
  v = 0;
  while (v < nreg) { int in = v >= VBASE && !BIT (lin, v); gext[v] = in ? 7 : 0; gk[v] = in ? 2 : 0; gkv[v] = 0; v++; }
  /* constants: 2 no def seen yet, 1 one constant, 0 not one */
  i = 0;
  while (i < ncode) {
    struct ins *c = &code[i];
    int j = 0;
    uses_defs (c);
    while (j < nd) {
      int dv = dd[j];
      if (dv >= VBASE && dv < nreg && gk[dv]) {
        if (c->op == O_LI && c->sub == 0 && dv == c->d && (gk[dv] == 2 || gkv[dv] == c->c)) { gk[dv] = 1; gkv[dv] = c->c; }
        else gk[dv] = 0;
      }
      j++;
    }
    i++;
  }
  v = 0; while (v < nreg) { if (gk[v] == 2) gk[v] = 0; v++; }
  while (changed) {
    changed = 0;
    i = 0;
    while (i < ncode) {
      struct ins *c = &code[i];
      int j = 0;
      uses_defs (c);
      while (j < nd) {
        int dv = dd[j];
        if (dv >= VBASE && dv < nreg && gext[dv]) {
          int r = dv == c->d && c->op != O_PASS && c->op != O_ENTRY ? ext_res (c, gext) : 0;
          if ((gext[dv] & r) != gext[dv]) { gext[dv] = (unsigned char) (gext[dv] & r); changed = 1; }
        }
        j++;
      }
      i++;
    }
  }
}
/* the low 32 bits only: need[v] 0 none of v's bits is read, 1 its low 32 only, 2 more; an extension to 64 bits (U32, I32)
   whose result is read low 32 bits only is a copy */
static unsigned char *need;
static long long needcap;
static int need_of (struct ins *c, int r)   /* the bits of register r instruction c reads */
{
  int nd0 = c->d >= VBASE && c->d < nreg ? need[c->d] : 2;
  switch (c->op) {
  case O_MOV: return nd0;
  case O_BIN:
    if (c->sub == B_ADD || c->sub == B_SUB || c->sub == B_MUL || c->sub == B_AND || c->sub == B_OR || c->sub == B_XOR) return nd0;
    if (c->sub == B_SHL) return r == c->a ? (nd0 ? nd0 : 0) : (nd0 ? 1 : 0);   /* the amount: its low 6 bits */
    if ((c->sub == B_SHR || c->sub == B_SAR) && r != c->a) return nd0 ? 1 : 0;
    return 2;
  case O_BINI:
    if (c->sub == B_ADD || c->sub == B_AND || c->sub == B_OR || c->sub == B_XOR || c->sub == B_SHL) return nd0;
    return 2;
  case O_UN:
    if (c->sub == U_NEG || c->sub == U_INV) return nd0;
    if (c->sub == U_U32 || c->sub == U_I32 || c->sub == U_U8 || c->sub == U_U16 || c->sub == U_I8 || c->sub == U_I16) return nd0 ? 1 : 0;
    return 2;
  case O_ST: return r == c->a && r != c->b && c->sub <= 4 ? 1 : 2;
  case O_STC: return c->sub <= 4 ? 1 : 2;
  }
  return 2;
}
static long long narrow (void)
{
  long long i, n = 0;
  int changed = 1;
  need = grow (need, &needcap, nreg + 1, 1);
  zero (need, nreg + 1);
  while (changed) {
    changed = 0;
    i = ncode - 1;
    while (i >= 0) {
      struct ins *c = &code[i];
      int j = 0;
      uses_defs (c);
      while (j < nu) {
        int r = uu[j];
        if (r >= VBASE && r < nreg && need[r] < 2) {
          int k = need_of (c, r);
          if (k > need[r]) { need[r] = (unsigned char) k; changed = 1; }
        }
        j++;
      }
      i--;
    }
  }
  i = 0;
  while (i < ncode) {
    struct ins *c = &code[i];
    if (c->op == O_UN && (c->sub == U_U32 || c->sub == U_I32) && c->d >= VBASE && c->d < nreg && need[c->d] <= 1) { to_mov (c, c->a); n++; }
    i++;
  }
  return n;
}
/* arm's flags' chain: a number in place of b (bi) or of a (ai: rsb, rsc), where an A32 form takes it: the form, its
   twin with the number negated (adds x, -k is subs x, k for k not 0, carry and all; cmp and cmn the same but for V,
   which no low word's compare is read for), or inverted (adc x, k is sbc x, ~k, flags and all) */
static int arm_enc (long long k);
static int flg_enc (int op, long long k)
{
  int nz = (k & 4294967295LL) != 0;
  if (arm_enc (k) >= 0) return 1;
  if (op == F_ADDS || op == F_SUBS || op == F_CMP) return nz && arm_enc (-k) >= 0;
  if (op == F_ADC || op == F_SBC || op == F_SBCS) return arm_enc (~k) >= 0;
  return 0;
}
static void flg_imm (struct ins *c)
{
  int kb = c->b >= VBASE && c->b < nreg && kis[c->b], ka = c->a == R_ZERO || (c->a >= VBASE && c->a < nreg && kis[c->a]);
  long long k;
  if (c->sub == F_SET || c->bi || c->ai) return;
  if (kb && c->a != R_ZERO) {   /* (0 - k: b stays a register, the zero's rsb takes it) */
    k = kval[c->b];
    if (c->shk == 3) k = (long long) ((int) k >> 31);
    if (flg_enc (c->sub, k)) { c->bi = 1; c->bk = k; c->b = -1; c->shk = 0; c->sha = 0; }
    return;
  }
  if (!ka) return;
  k = c->a == R_ZERO ? 0 : kval[c->a];
  if ((c->sub == F_ADDS || c->sub == F_ADC) && !c->shk && flg_enc (c->sub, k)) { c->a = c->b; c->b = -1; c->bi = 1; c->bk = k; }
  else if ((c->sub == F_SUBS || c->sub == F_SBC || c->sub == F_SBCS || c->sub == F_CMP) && arm_enc (k) >= 0) { c->a = c->b; c->b = -1; c->ai = 1; c->bk = k; }
}
struct lvn { int op, sub, a, b, va, vb, d, vd; long long c; };
static struct lvn lvn[256];
static int nlvn, memver;
static void prop_block (long long b)
{
  long long i = blks[b].from;
  while (i < blks[b].to) {
    struct ins *c = &code[i];
    int j, e = 0;
    if (c->op == O_NOP || c->op == O_ROW || c->op == O_LABEL) { i++; continue; }
    if (c->op != O_PASS && c->op != O_ENTRY) { c->a = copy_of (c->a); c->b = copy_of (c->b); }
    if (c->op == O_BIN) {
      int ka = c->a >= VBASE && kis[c->a], kb = c->b >= VBASE && kis[c->b];
      int op = c->sub;
      long long r;
      if (ka && kb && fold_bin (op, kval[c->a], kval[c->b], &r)) to_li (c, r);
      else {
        /* a constant on the left of what commutes goes right */
        if (ka && !kb && (op == B_ADD || op == B_MUL || op == B_AND || op == B_OR || op == B_XOR || op == B_EQ || op == B_NE)) {
          int t = c->a; c->a = c->b; c->b = t; ka = 0; kb = 1;
        }
        if (kb) {
          long long k = kval[c->b];
          int l2 = log2of (k);
          if (k == 0 && (op == B_ADD || op == B_SUB || op == B_OR || op == B_XOR || op == B_SHL || op == B_SHR || op == B_SAR)) to_mov (c, c->a);
          else if (k == 0 && (op == B_MUL || op == B_AND)) to_li (c, 0);
          else if (k == 1 && (op == B_MUL || op == B_DIV || op == B_DIVU)) to_mov (c, c->a);
          else if (k == -1 && op == B_AND) to_mov (c, c->a);
          else if (l2 > 0 && op == B_MUL) { c->op = O_BINI; c->sub = B_SHL; c->c = l2; c->b = -1; }
          else if (l2 > 0 && op == B_DIVU) { c->op = O_BINI; c->sub = B_SHR; c->c = l2; c->b = -1; }
          else if (l2 > 0 && op == B_REMU && fits12 (k - 1)) { c->op = O_BINI; c->sub = B_AND; c->c = k - 1; c->b = -1; }
          else if ((op == B_ADD || op == B_AND || op == B_OR || op == B_XOR || op == B_LT || op == B_LTU) && fits12 (k)) { c->op = O_BINI; c->c = k; c->b = -1; }
          else if (op == B_SUB && fits12 (-k)) { c->op = O_BINI; c->sub = B_ADD; c->c = -k; c->b = -1; }
          else if ((op == B_SHL || op == B_SHR || op == B_SAR) && k >= 0 && k < (word32 ? 32 : 64)) { c->op = O_BINI; c->c = k; c->b = -1; }
          else if ((op == B_EQ || op == B_NE) && k == 0) c->b = R_ZERO;
        } else if (ka && kval[c->a] == 0 && op == B_SUB) { c->op = O_UN; c->sub = U_NEG; c->a = c->b; c->b = -1; }
      }
    }
    if (c->op == O_FLG) flg_imm (c);
    if (c->op == O_BINI && c->a >= VBASE && kis[c->a]) { long long r; if (fold_bin (c->sub, kval[c->a], c->c, &r)) to_li (c, r); }
    if (c->op == O_BINI && c->c == 0 && (c->sub == B_ADD || c->sub == B_OR || c->sub == B_XOR || c->sub == B_SHL || c->sub == B_SHR || c->sub == B_SAR)) to_mov (c, c->a);
    if (c->op == O_UN && c->a >= VBASE && kis[c->a]) to_li (c, fold_un (c->sub, kval[c->a]));
    /* an extension of a value that has it already */
    if (c->op == O_UN && c->a >= VBASE && c->a < nreg) {
      int x = ext[c->a];
      if ((c->sub == U_U32 && (x & 1)) || (c->sub == U_I32 && (x & 2)) || (c->sub == U_BOOL && (x & 4))) to_mov (c, c->a);
      else if ((x & 4) && (c->sub == U_U8 || c->sub == U_U16 || c->sub == U_I8 || c->sub == U_I16)) to_mov (c, c->a);
    }
    if (c->op == O_BIN && c->sub == B_NE && c->b == R_ZERO && c->a >= VBASE && c->a < nreg && (ext[c->a] & 4)) to_mov (c, c->a);
    if (c->op == O_BR && c->b >= VBASE && kis[c->b] && kval[c->b] == 0) c->b = R_ZERO;
    if ((c->op == O_ST || c->op == O_STC) && c->a >= VBASE && c->a < nreg && kis[c->a] && kval[c->a] == 0 && c->a != c->b
        && !(cur_abi == 1 && (c->c < -3000 || c->c > 3000))) c->a = R_ZERO;   /* (arm: lr makes the zero; an offset past ldr's reach would need it too) */
    /* the same operation of the same values again in the block: a copy of the first's result */
    if (c->op == O_ST || c->op == O_PASS) memver++;   /* (a load again: the same only while no store or call came between) */
    if ((c->op == O_BIN || c->op == O_BINI || c->op == O_UN || c->op == O_FPA || c->op == O_LD) && c->d >= VBASE && c->d < nreg
        && (c->a < 0 || (c->a >= VBASE && c->a < nreg) || c->a == R_ZERO || c->a == R_FP)
        && (c->b < 0 || (c->b >= VBASE && c->b < nreg) || c->b == R_ZERO || c->b == R_FP) && c->d != c->a && c->d != c->b) {
      long long h, n = 0;
      if (c->op == O_BIN && c->b >= VBASE && c->a > c->b && (c->sub == B_ADD || c->sub == B_MUL || c->sub == B_AND || c->sub == B_OR || c->sub == B_XOR || c->sub == B_EQ || c->sub == B_NE)) {
        int t = c->a; c->a = c->b; c->b = t;   /* what commutes in one order, so that b + a is a + b again */
      }
      h = (((long long) c->op * 31 + c->sub) * 131 + c->a * 7 + c->b * 13 + c->c * 17) & 255;
      int va = c->a >= 0 ? ver[c->a] : 0, vb = c->op == O_LD ? memver : c->b >= 0 ? ver[c->b] : 0, hit = -1;
      while (n < 256 && lvn[h].d >= 0) {
        struct lvn *x = &lvn[h];
        if (x->op == c->op && x->sub == c->sub && x->a == c->a && x->b == c->b && x->c == c->c && x->va == va && x->vb == vb && ver[x->d] == x->vd) { hit = x->d; break; }
        h = (h + 1) & 255; n++;
      }
      if (hit >= 0) to_mov (c, hit);
      else if (n < 256 && nlvn < 192) {
        lvn[h].op = c->op; lvn[h].sub = c->sub; lvn[h].a = c->a; lvn[h].b = c->b; lvn[h].c = c->c; lvn[h].va = va; lvn[h].vb = vb;
        lvn[h].d = c->d; lvn[h].vd = ver[c->d] + 1; nlvn++;   /* its version once defined here */
      }
    }
    /* what the result is known to be */
    e = ext_res (c, ext);
    uses_defs (c);
    j = 0;
    while (j < nd) { int dv = dd[j]; if (dv >= VBASE && dv < nreg) { kis[dv] = 0; ver[dv]++; csrc[dv] = -1; ext[dv] = 0; } j++; }
    if (c->d >= VBASE && c->d < nreg && c->op != O_PASS && c->op != O_ENTRY) ext[c->d] = (unsigned char) e;
    if (c->op == O_LI && c->d >= VBASE && c->d < nreg && c->sub == 0) { kis[c->d] = 1; kval[c->d] = c->c; }
    if (c->op == O_MOV && c->d >= VBASE && c->d < nreg && c->a >= VBASE && c->a < nreg && c->d != c->a) {
      csrc[c->d] = c->a; cver[c->d] = ver[c->a]; cmyver[c->d] = ver[c->d];
      if (kis[c->a]) { kis[c->d] = 1; kval[c->d] = kval[c->a]; }
    }
    i++;
  }
}
static long long prev_real (long long i, long long from)
{
  long long k = i - 1;
  while (k >= from && (code[k].op == O_NOP || code[k].op == O_ROW || (code[k].op == O_LABEL && code[k].sub))) k--;   /* (a label no one jumps to too) */
  return k;
}
static int negc[NB];
static void fuse_block (long long b)
{
  long long i = blks[b].from;
  while (i < blks[b].to) {
    struct ins *c = &code[i];
    if (c->op == O_LD || c->op == O_ST) {
      int base = c->op == O_LD ? c->a : c->b;
      long long k = prev_real (i, blks[b].from);
      if (k >= blks[b].from && base >= VBASE && base < nreg && code[k].op == O_BINI && code[k].sub == B_ADD && code[k].d == base
          && usecount[base] == 1 && defcount[base] == 1 && fits12 (code[k].c + c->c) && code[k].a != base
          && (c->op == O_LD || c->a != base)) {
        int nb = code[k].a;
        if (c->op == O_LD) c->a = nb; else c->b = nb;
        c->c += code[k].c;
        code[k].op = O_NOP;
        usecount[base]--; if (nb < nreg) usecount[nb]++;
      }
    }
    /* a branch on a value made just before it, dead past the branch (its only use; the web may have other defs, as
       the value of && or ||): the compare in the branch */
    if (c->op == O_BR && c->b == R_ZERO && c->a >= VBASE && c->a < nreg && i == blks[b].to - 1 && !BIT (lout + b * words, c->a)) {
      long long k = prev_real (i, blks[b].from);
      if (k >= blks[b].from && code[k].d == c->a && code[k].op != O_ST && code[k].op != O_BR) {
        struct ins *e = &code[k];
        int inv = c->sub == B_EQ;   /* jz: the branch where the value is 0 */
        if (e->op == O_BIN && e->sub >= B_EQ && e->sub <= B_GEU) {
          c->sub = inv ? negc[e->sub] : e->sub; c->a = e->a; c->b = e->b;
          e->op = O_NOP;
          /* arm: b one constant (every def of it the same li): cmp's immediate, cmn's, or lr */
          if (cur_abi == 1 && c->b >= VBASE && c->b < nreg && gk[c->b] == 1 && c->a != R_ZERO) { c->bi = 1; c->bk = gkv[c->b]; c->b = -1; }
        } else if ((cur_abi == 2 || cur_abi == 3 || cur_abi == 1) && e->op == O_BINI && (e->sub == B_LT || e->sub == B_LTU) && e->c >= 0 && e->c < 4096 && e->a != R_ZERO) {
          c->sub = inv ? negc[e->sub] : e->sub; c->a = e->a; c->b = -1; c->bi = 1; c->bk = e->c;   /* (aarch64: subs's immediate; x86_64: cmp's) */
          e->op = O_NOP;
        } else if (e->op == O_UN && (e->sub == U_BOOL || e->sub == U_NOT)) {
          int t = e->sub == U_NOT;
          c->sub = (inv ^ t) ? B_EQ : B_NE; c->a = e->a; c->b = R_ZERO;
          e->op = O_NOP;
        } else if (e->op == O_FLG && e->sub == F_SET) {   /* (arm's pairs: on the flags the compare left) */
          c->sub = inv ? negc[e->c] : (int) e->c; c->a = R_ZERO; c->b = R_ZERO; c->flg = 1;
          e->op = O_NOP;
        }
      }
    }
    /* M2: a branch comparing with one constant (every def of b the same li): the compare's immediate (x86_64: cmp's
       imm32; arm: cmp's, cmn's, or lr; riscv64 has no compare with a number, aarch64 makes the li anyway) */
    if ((cur_abi == 3 || cur_abi == 1) && c->op == O_BR && !c->bi && !c->flg && !c->mem && c->a != R_ZERO && c->b >= VBASE && c->b < nreg
        && gk[c->b] == 1) {
      long long k = gkv[c->b];
      if (cur_abi == 1 || (k >= -2147483648LL && k <= 2147483647LL)) { usecount[c->b]--; c->bi = 1; c->bk = k; c->b = -1; }
    }
    i++;
  }
}
static void local_opts (void)
{
  long long b;
  nreg = VBASE + nvreg;
  kval = grow (kval, &kcap, nreg + 1, 8);
  kis = grow (kis, &kicap, nreg + 1, 1);
  csrc = grow (csrc, &c1cap, nreg + 1, (long long) sizeof (int));
  cver = grow (cver, &c2cap, nreg + 1, (long long) sizeof (int));
  cmyver = grow (cmyver, &c3cap, nreg + 1, (long long) sizeof (int));
  ver = grow (ver, &c4cap, nreg + 1, (long long) sizeof (int));
  negc[B_EQ] = B_NE; negc[B_NE] = B_EQ; negc[B_LT] = B_GE; negc[B_GE] = B_LT; negc[B_LTU] = B_GEU; negc[B_GEU] = B_LTU;
  negc[B_GT] = B_LE; negc[B_LE] = B_GT; negc[B_GTU] = B_LEU; negc[B_LEU] = B_GTU;
  ext = grow (ext, &extcap, nreg + 1, 1);
  gfacts ();
  b = 0;
  while (b < nblk) {
    /* a block only the one before falls into (no label: past a branch) keeps what was known */
    if (b == 0 || code[blks[b].from].op == O_LABEL) {
      { long long v = 0; while (v < nreg) { kis[v] = gk[v]; kval[v] = gkv[v]; ext[v] = gext[v]; v++; } }
      { int h = 0; while (h < 256) lvn[h++].d = -1; nlvn = 0; }
      { long long v = 0; while (v < nreg) { csrc[v] = -1; ver[v] = 0; v++; } }
    }
    prop_block (b);
    b++;
  }
  live_dce ();   /* (copies made dead go first: a compare just before its branch) */
  count_uses ();
  b = 0; while (b < nblk) { fuse_block (b); b++; }
}

/* ---- sums and shifts again: of two instructions one after the other, the first's result read only by the second,
   t = x + k; u = t << s  as  t = x << s; u = t + (k << s);   t = y + k; w = b + t  as  t = b + y; w = t + k;
   t = x + k; w = t + j  as  w = x + (k + j): the constants go last, where a load or store takes them, and the same
   x << s or b + y again is a copy (local_opts once more) */
static long long next_real0 (long long i) { while (i < ncode && (code[i].op == O_NOP || code[i].op == O_ROW || (code[i].op == O_LABEL && code[i].sub))) i++; return i; }
static long long reassoc (void)
{
  long long i, n = 0;
  count_uses ();
  i = 0;
  while (i < ncode) {
    struct ins *c = &code[i], *u;
    long long k;
    int t = c->d;
    if (c->op != O_BINI || c->sub != B_ADD || t < VBASE || t >= nreg || defcount[t] != 1 || usecount[t] != 1 || c->a == t) { i++; continue; }
    k = next_real0 (i + 1);
    if (k >= ncode) break;
    u = &code[k];
    if (u->op == O_BINI && u->sub == B_SHL && u->a == t && u->c >= 0 && u->c < (word32 ? 32 : 64) && fits12 ((long long) ((unsigned long long) c->c << u->c))) {
      long long kk = (long long) ((unsigned long long) c->c << u->c);
      c->sub = B_SHL; c->c = u->c;
      u->sub = B_ADD; u->c = kk;
      n++;
    } else if (u->op == O_BIN && u->sub == B_ADD && (u->a == t) != (u->b == t) && u->d >= VBASE) {
      int base = u->a == t ? u->b : u->a;
      if (base >= 0 && base != t) {
        long long kk = c->c;
        c->op = O_BIN; c->sub = B_ADD; c->b = base; c->c = 0;   /* t = y + b */
        u->op = O_BINI; u->sub = B_ADD; u->a = t; u->b = -1; u->c = kk;
        if (base < nreg) usecount[base]++;
        n++;
      }
    } else if (u->op == O_BINI && u->sub == B_ADD && u->a == t && fits12 (c->c + u->c)) {
      u->a = c->a; u->c += c->c;
      c->op = O_NOP;
      n++;
    }
    i++;
  }
  return n;
}
/* ---- loop-invariant constants: in a loop (blocks h .. e, e's jump back to h the last) entered only where the block
   before h falls into it, a variable defined once, by a constant (LI), an address on the frame (FPA) or a global's
   address (cc_global's record and its copy out of V), is defined before h's label instead */
static struct ins *code2;
static long long code2cap;
static long long *moveto, mtcap;     /* per instruction: the header block it goes before, -1 none */
static int *npred, *predmin, *predmax;
static long long npcap, pmncap, pmxcap;
static int is_global_pass (struct ins *c)
{
  struct pinfo *p;
  if (c->op != O_PASS || c->nrec != 1 || c->rec < 0) return 0;
  p = plook (rname (recs[c->rec]));
  return p && p->code == P_GLOBAL;
}
static long long licm (void)
{
  long long b, i, n = 0;
  find_blocks ();
  liveness ();
  count_uses ();
  moveto = grow (moveto, &mtcap, ncode + 1, 8);
  i = 0; while (i < ncode) moveto[i++] = -1;
  npred = grow (npred, &npcap, nblk + 1, (long long) sizeof (int));
  predmin = grow (predmin, &pmncap, nblk + 1, (long long) sizeof (int));
  predmax = grow (predmax, &pmxcap, nblk + 1, (long long) sizeof (int));
  b = 0; while (b < nblk) { npred[b] = 0; predmin[b] = (int) nblk; predmax[b] = -1; b++; }
  b = 0;
  while (b < nblk) {
    int k = 0;
    while (k < blks[b].nsucc) {
      int t = blks[b].succ[k];
      npred[t]++; if (b < predmin[t]) predmin[t] = (int) b; if (b > predmax[t]) predmax[t] = (int) b;
      k++;
    }
    b++;
  }
  /* the innermost first: a header's loop ends where its last jump back is */
  b = nblk - 1;
  while (b >= 1) {
    long long h = b, e = predmax[b], x;
    int ok, calls;
    b--;
    if (e < h || code[blks[h].from].op != O_LABEL) continue;
    /* entered by falling in from h - 1 only: no jump into h .. e from outside */
    ok = blks[h - 1].nsucc > 0 && code[blks[h - 1].to - 1].op != O_JMP;
    { int k = 0, f = 0; while (k < blks[h - 1].nsucc) { if (blks[h - 1].succ[k] == h) f = 1; k++; } if (!f) ok = 0; }
    if (predmin[h] < h - 1) ok = 0;
    x = h + 1;
    while (ok && x <= e) { if (predmin[x] < h || predmax[x] > e) ok = 0; x++; }
    if (!ok) continue;
    calls = 0;
    if (GLOOP) { x = blks[h].from; while (x < blks[e].to) { if (code[x].op == O_PASS && (code[x].clob & CALLER) == CALLER) calls = 1; x++; } }
    x = blks[h].from;
    while (x < blks[e].to) {
      struct ins *c = &code[x];
      if (moveto[x] < 0 && (((c->op == O_LI && (c->sub <= 1 || (c->sub == 3 && !calls))) || c->op == O_FPA) && c->d >= VBASE && c->d < nreg && defcount[c->d] == 1)) { moveto[x] = h; n++; }
      else if (moveto[x] < 0 && !calls && is_global_pass (c) && x + 1 < blks[e].to && code[x + 1].op == O_MOV && code[x + 1].a == R_V
               && code[x + 1].d >= VBASE && code[x + 1].d < nreg && defcount[code[x + 1].d] == 1 && !BIT (lin + h * words, R_V)) {
        moveto[x] = h; moveto[x + 1] = h; n++; x++;
      }
      x++;
    }
  }
  if (n == 0) return 0;
  /* the code again: what moves, before its header's label, in its order */
  code2 = grow (code2, &code2cap, ncode + 1, (long long) sizeof (struct ins));
  {
    long long o = 0;
    b = 0;
    while (b < nblk) {
      long long y = blks[b].from;
      i = 0;
      while (i < ncode) { if (moveto[i] == b) code2[o++] = code[i]; i++; }
      while (y < blks[b].to) { if (moveto[y] < 0) code2[o++] = code[y]; y++; }
      b++;
    }
    { struct ins *t = code; long long tc = ccap; code = code2; ccap = code2cap; code2 = t; code2cap = tc; ncode = o; }
  }
  return n;
}
/* ---- M2 2: a global's load (and on x86_64 its store) at its address in one instruction.
   x86_64: a load of 8 or 4 bytes (movq.p, movl.p: zero-extended), a store of 1, 2, 4, 8 (mov*.pr) at an O_LI 3's
   register + c (that register defined once) is the instruction at the global's address + c (O_LD, O_ST gl), rip-relative;
   the O_LI goes where nothing else reads it. riscv64: a load at the register cc_global's record and its copy out of V
   define once and only it reads is that record's cc_ldg_X (auipc, the load: optgl.pl's, on the shared page) at the
   address + c, V then its result, where V is free there */
static int fits32 (long long c);
static long long *gdefi, gdcap;
static long long nxrec;   /* records of ffopt's own past nrec (this message's) */
static unsigned char ldgn[16][16];
static int x_rec (void)   /* a record of ffopt's own: its index (past nrec, never sent unless an instruction passes it) */
{
  long long k = nrec + nxrec;
  if (k >= rooms) {
    long long n = 2 * (k + 1), j = 0;
    struct rec **r = alloc (n * (long long) sizeof (struct rec *));
    while (j < rooms) { r[j] = recs[j]; j++; }
    while (j < n) { r[j] = alloc ((long long) sizeof (struct rec)); j++; }
    recs = r; rooms = n;
  }
  nxrec++;
  return (int) k;
}
static int ldg_rec (struct rec *g, long long off, int sub)   /* cc_ldg_X of cc_global's record g at its address + off */
{
  static char *tn[13] = { 0, "u8", "u16", 0, "u32", 0, 0, 0, "i64", "i8", "i16", 0, "i32" };
  int k = x_rec (), j = 0;
  struct rec *r = recs[k];
  char *t = tn[sub];
  unsigned char *nm = ldgn[sub];
  if (!nm[0]) { char *p = "cc_ldg_"; while (*p) nm[j++] = (unsigned char) *p++; while (*t) nm[j++] = (unsigned char) *t++; nm[j] = 0; }
  j = 0; while (j < 8) { r->w[j] = 0; j++; }
  r->kind = 1; r->w[0] = g->w[0]; r->w[1] = 1; r->w[2] = g->w[2] + off; r->w[6] = slen ((char *) nm);
  r->bytes = nm; r->nbytes = pad8 (r->w[6] + 1);
  return k;
}
static int blk_of (long long i) { int b = 0; while (b < nblk && !(blks[b].from <= i && i < blks[b].to)) b++; return b; }
static int live_from (long long i, int b, int r)   /* register r live just before instruction i of block b (or past b's end) */
{
  long long k = i;
  while (k < blks[b].to) {
    int j = 0, d = 0;
    uses_defs (&code[k]);
    while (j < nu) { if (uu[j] == r) return 1; j++; }
    j = 0; while (j < nd) { if (dd[j] == r) d = 1; j++; }
    if (d) return 0;
    k++;
  }
  return BIT (lout + (long long) b * words, r) != 0;
}
static void gfold (void)
{
  long long i, n = 0;
  find_blocks ();
  liveness ();
  count_uses ();
  gdefi = grow (gdefi, &gdcap, nreg + 1, 8);
  i = 0; while (i < nreg) gdefi[i++] = -1;
  i = 0;
  while (i < ncode) {
    struct ins *c = &code[i];
    if (cur_abi == 3 && c->op == O_LI && c->sub == 3 && c->d >= VBASE && c->d < nreg && defcount[c->d] == 1) gdefi[c->d] = i;
    if (cur_abi == 4 && c->op == O_MOV && c->a == R_V && c->d >= VBASE && c->d < nreg && defcount[c->d] == 1 && usecount[c->d] == 1) {
      long long p = i - 1;
      while (p >= 0 && (code[p].op == O_NOP || code[p].op == O_ROW)) p--;
      if (p >= 0 && is_global_pass (&code[p])) gdefi[c->d] = i;
    }
    i++;
  }
  i = 0;
  while (i < ncode) {
    struct ins *c = &code[i];
    if (cur_abi == 3 && c->op == O_LD && !c->gl && c->b < 0 && (c->sub == 8 || c->sub == 4) && c->a >= VBASE && c->a < nreg && gdefi[c->a] >= 0
        && fits32 (c->c)) { c->gl = (int) code[gdefi[c->a]].c + 1; c->a = -1; n++; }
    else if (cur_abi == 3 && c->op == O_ST && !c->gl && c->b >= VBASE && c->b < nreg && gdefi[c->b] >= 0 && c->a != R_ZERO
             && (c->sub == 1 || c->sub == 2 || c->sub == 4 || c->sub == 8) && fits32 (c->c)) { c->gl = (int) code[gdefi[c->b]].c + 1; c->b = -1; n++; }
    else if (cur_abi == 4 && c->op == O_LD && c->b < 0 && c->a >= VBASE && c->a < nreg && gdefi[c->a] >= 0 && c->sub >= 1 && c->sub <= 12
             && (c->sub != 3 && c->sub != 5 && c->sub != 6 && c->sub != 7 && c->sub != 11) && fits32 (c->c) && !live_from (i, blk_of (i), R_V) && !live_from (gdefi[c->a] + 1, blk_of (gdefi[c->a]), R_V)) {
      long long m = gdefi[c->a], p = m - 1;
      while (code[p].op == O_NOP || code[p].op == O_ROW) p--;
      c->gl = ldg_rec (recs[code[p].rec], c->c, c->sub) + 1;
      code[p].op = O_NOP; code[m].op = O_NOP;   /* (the address unread now: neither made) */
      gdefi[c->a] = -1;
      n++;
    }
    i++;
  }
  if (n == 0) return;
  if (cur_abi == 4) {   /* each such load: its record (V), then V's copy */
    long long o = 0;
    code2 = grow (code2, &code2cap, ncode + n + 1, (long long) sizeof (struct ins));
    i = 0;
    while (i < ncode) {
      struct ins c = code[i];
      if (c.op == O_LD && c.gl) {
        struct ins *e = &code2[o++];
        zero (e, (long long) sizeof (struct ins));
        e->op = O_PASS; e->d = e->a = e->b = -1; e->cell = -1; e->rec = c.gl - 1; e->nrec = 1;
        e->defs = 1LL << R_V; e->clob = 1LL << R_V;
        c.op = O_MOV; c.a = R_V; c.b = -1; c.c = 0; c.gl = 0; c.sub = 0; c.cell = -1;
      }
      code2[o++] = c;
      i++;
    }
    { struct ins *t = code; long long tc = ccap; code = code2; ccap = code2cap; code2 = t; code2cap = tc; ncode = o; }
  }
  find_blocks ();
  live_dce ();
}
/* ---- M2 3: a constant, an address of FP or a global's (defined once, rematerialised) live across a call and read only
   outside loops: made again just before each read (a register of its own each), so that no callee-saved register holds it */
#ifndef RCALL
#define RCALL 30
#endif
static unsigned char *rcv;
static long long rcvcap;
static struct ins *old;
static long long oldcap;
static void rcall (void)
{
  long long b, i, n0, o = 0, n = 0;
  find_blocks ();
  liveness ();
  count_uses ();
  rcv = grow (rcv, &rcvcap, nreg + 1, 1);
  zero (rcv, nreg + 1);
  b = 0;
  while (b < nblk) {   /* rcv 1: live past a call */
    long long w = 0;
    while (w < words) { ltmp[w] = lout[b * words + w]; w++; }
    i = blks[b].to - 1;
    while (i >= blks[b].from) {
      struct ins *c = &code[i];
      int j = 0;
      uses_defs (c);
      if (c->op == O_PASS && (c->clob & CALLER) == CALLER) { int v = VBASE; while (v < nreg) { if (BIT (ltmp, v)) rcv[v] = 1; v++; } }
      while (j < nd) { if (dd[j] >= 0 && dd[j] < nreg) CLR (ltmp, dd[j]); j++; }
      j = 0; while (j < nu) { if (uu[j] >= 0 && uu[j] < nreg) SET (ltmp, uu[j]); j++; }
      i--;
    }
    b++;
  }
  /* rcv 2: and its def one of those; 3: read in a loop (stays); a cell's variable stays */
  { long long k = 0; while (k < ncell) { if (cells[k].var >= VBASE && cells[k].var < nreg) rcv[cells[k].var] = 0; k++; } }
  i = 0;
  while (i < ncode) {
    struct ins *c = &code[i];
    if (c->d >= VBASE && c->d < nreg && rcv[c->d] == 1 && defcount[c->d] == 1 && (c->op == O_FPA || (c->op == O_LI && (c->sub == 0 || c->sub == 3)))) rcv[c->d] = 2;
    i++;
  }
  b = 0;
  while (b < nblk) {
    if (blks[b].loop) { i = blks[b].from; while (i < blks[b].to) { int j = 0; uses_defs (&code[i]); while (j < nu) { if (uu[j] >= VBASE && uu[j] < nreg && rcv[uu[j]] == 2) rcv[uu[j]] = 3; j++; } i++; } }
    b++;
  }
  i = 0; while (i < ncode) { struct ins *c = &code[i]; if (c->d >= VBASE && c->d < nreg && rcv[c->d] == 2 && defreg (c) == c->d) n++; i++; }
  if (n == 0) return;
  /* each read: the def again into a register of its own just before it */
  n0 = ncode;
  old = grow (old, &oldcap, n0 + 1, (long long) sizeof (struct ins));
  i = 0; while (i < n0) { old[i] = code[i]; i++; }
  {
    long long *dat = alloc ((nreg + 1) * 8);
    int v = 0;
    while (v < nreg) dat[v++] = -1;
    i = 0; while (i < n0) { if (old[i].d >= VBASE && old[i].d < nreg && rcv[old[i].d] == 2 && defreg (&old[i]) == old[i].d) dat[old[i].d] = i; i++; }
    ncode = 0;
    i = 0;
    while (i < n0) {
      struct ins c = old[i];
      struct ins *e;
      if (c.op != O_NOP && c.op != O_ROW && c.op != O_LABEL && c.op != O_PASS && c.op != O_ENTRY) {
        if (c.a >= VBASE && c.a < nreg && dat[c.a] >= 0) { int t = newv (), a0 = c.a; e = emit_ins (O_NOP); *e = old[dat[a0]]; e->d = t; if (c.b == a0) c.b = t; c.a = t; o++; }
        if (c.b >= VBASE && c.b < nreg && dat[c.b] >= 0) { int t = newv (); e = emit_ins (O_NOP); *e = old[dat[c.b]]; e->d = t; c.b = t; o++; }
      }
      if (c.d >= VBASE && c.d < nreg && dat[c.d] == i) { i++; continue; }   /* (the def itself: read nowhere now) */
      e = emit_ins (O_NOP); *e = c;
      i++;
    }
  }
  find_blocks ();
  live_dce ();
}
/* ---- aarch64's shifted operands: t = x SHIFT k just before u = a OP t (t read only there; OP add, sub, and, orr,
   eor) is u = a OP (x SHIFT k), one instruction; t = a + b (or a + (b << the size's bits)) just before a load of
   [t] (t read only there): the load of [a, b] (ldr.reg) */
static void a64_fuse (void)
{
  long long b = 0;
  count_uses ();
  while (b < nblk) {
    long long i = blks[b].from;
    while (i < blks[b].to) {
      struct ins *c = &code[i];
      if (c->op == O_BIN && !c->shk && (c->sub == B_ADD || c->sub == B_SUB || c->sub == B_AND || c->sub == B_OR || c->sub == B_XOR)) {
        long long k = prev_real (i, blks[b].from);
        struct ins *e = k >= blks[b].from ? &code[k] : 0;
        if (e && e->op == O_BINI && (e->sub == B_SHL || e->sub == B_SHR || e->sub == B_SAR) && e->c > 0 && e->c < 64
            && e->d >= VBASE && e->d < nreg && usecount[e->d] == 1 && defcount[e->d] == 1 && e->a != e->d && e->a != R_SP) {
          int t = e->d;
          if (c->a == t && c->b != t && c->sub != B_SUB) { c->a = c->b; c->b = t; }
          if (c->b == t && c->a != t) {
            c->shk = e->sub == B_SHL ? 1 : e->sub == B_SHR ? 2 : 3; c->sha = (int) e->c; c->b = e->a;
            e->op = O_NOP;
          }
        }
      }
      if (c->op == O_LD && c->b < 0 && c->c == 0 && c->a >= VBASE && c->a < nreg && usecount[c->a] == 1 && defcount[c->a] == 1) {
        long long k = prev_real (i, blks[b].from);
        struct ins *e = k >= blks[b].from ? &code[k] : 0;
        int lg = (c->sub & 7) == 1 ? 0 : (c->sub & 7) == 2 ? 1 : (c->sub & 7) == 4 ? 2 : 3;
        if (e && e->op == O_BIN && e->sub == B_ADD && e->d == c->a && (!e->shk || (e->shk == 1 && e->sha == lg))
            && e->a != R_ZERO && e->a != R_SP && e->a != R_FP && e->b != R_ZERO && e->b != R_SP && e->a != e->d && e->b != e->d) {
          c->a = e->a; c->b = e->b; c->sha = e->shk ? 1 : 0;
          e->op = O_NOP;
        }
      }
      i++;
    }
    b++;
  }
}

static int xswapc (int op)   /* the condition with its operands swapped */
{
  switch (op) {
  case B_LT: return B_GT; case B_GT: return B_LT; case B_LE: return B_GE; case B_GE: return B_LE;
  case B_LTU: return B_GTU; case B_GTU: return B_LTU; case B_LEU: return B_GEU; case B_GEU: return B_LEU;
  }
  return op;
}
/* ---- x86_64: a shift by 1..3 into an add (lea's index scaled), and the add into a load's address [a + b << s + c] */
static void x86_fuse (void)
{
  long long b = 0;
  count_uses ();
  while (b < nblk) {
    long long i = blks[b].from;
    while (i < blks[b].to) {
      struct ins *c = &code[i];
      if (c->op == O_BIN && !c->shk && c->sub == B_ADD) {
        long long k = prev_real (i, blks[b].from);
        struct ins *e = k >= blks[b].from ? &code[k] : 0;
        if (e && e->op == O_BINI && e->sub == B_SHL && e->c >= 1 && e->c <= 3 && e->d >= VBASE && e->d < nreg
            && usecount[e->d] == 1 && defcount[e->d] == 1 && e->a != e->d && e->a >= VBASE) {
          int t = e->d;
          if (c->a == t && c->b != t) { c->a = c->b; c->b = t; }
          if (c->b == t && c->a != t && c->a >= VBASE) { c->shk = 1; c->sha = (int) e->c; c->b = e->a; e->op = O_NOP; }
        }
      }
      if (c->op == O_LD && c->b < 0 && c->a >= VBASE && c->a < nreg && usecount[c->a] == 1 && defcount[c->a] == 1) {
        long long k = prev_real (i, blks[b].from);
        struct ins *e = k >= blks[b].from ? &code[k] : 0;
        if (e && e->op == O_BIN && e->sub == B_ADD && !e->mem && e->d == c->a && e->a >= VBASE && e->b >= VBASE && e->a != e->d && e->b != e->d) {
          c->a = e->a; c->b = e->b; c->sha = e->shk ? e->sha : 0;   /* (x86_64: sha the index's scale, log 2) */
          e->op = O_NOP;
        }
      }
      /* a load just before its only use, an operation or a compare: its memory the operand */
      if ((c->op == O_BIN && !c->shk && ((c->sub >= B_ADD && c->sub <= B_MUL) || (c->sub >= B_AND && c->sub <= B_XOR) || c->sub >= B_EQ))
          || (c->op == O_BR && !c->bi)) {
        long long k = prev_real (i, blks[b].from);
        struct ins *e = k >= blks[b].from ? &code[k] : 0;
        if (e && e->op == O_LD && e->b < 0 && e->d >= VBASE && e->d < nreg && usecount[e->d] == 1 && defcount[e->d] == 1
            && e->a != e->d && e->a != R_ZERO && e->a != R_SP && (e->a == R_FP || e->a >= VBASE)) {
          int t = e->d, com = c->op == O_BIN && (c->sub == B_ADD || c->sub == B_MUL || c->sub == B_AND || c->sub == B_OR || c->sub == B_XOR);
          if (c->op == O_BR && c->b == R_ZERO && c->a == t && (e->sub == 8 || c->sub == B_EQ || c->sub == B_NE)) {
            c->a = e->a; c->mem = e->sub; c->md = e->c; e->op = O_NOP;
          } else if (e->sub == 8 && c->b == t && c->a != t && c->a != R_ZERO) {
            c->b = e->a; c->mem = 8; c->md = e->c; e->op = O_NOP;
          } else if (e->sub == 8 && c->b != R_ZERO && c->a == t && c->b != t && (com || c->op == O_BR || c->sub >= B_EQ)) {
            if (!com) c->sub = xswapc (c->sub);
            c->a = c->b; c->b = e->a; c->mem = 8; c->md = e->c; e->op = O_NOP;
          }
        }
      }
      i++;
    }
    b++;
  }
}

/* ---- register allocation: Appel's iterated register coalescing */
static int nn;                       /* nodes: the registers 0 .. nn-1 */
static unsigned char *adjm;          /* the interference matrix, nn x nn bits */
static long long adjcap;
/* lists in a pool used again each round: an entry is its value and the next one's index */
static int *pool;
static long long npool, poolcap;
static int *adjh, *adjn, *mlh, *mln;
static long long c_adjh, c_adjn, c_mlh, c_mln;
static int *degree, *alias, *color, *state, *nospill;
static long long degcap, alcap, colcap, stcap, nscap;
static double *cost;
static long long costcap;
struct mv { int x, y; int st; };
static struct mv *mvs;
static long long nmv, mvcap;
enum { N_PRE, N_INIT, N_SIMP, N_FRZ, N_SPL, N_SPILLED, N_COAL, N_COLORED, N_STACK };
enum { M_WL, M_ACTIVE, M_COAL, M_CONSTR, M_FROZEN };
static int *selstk;
static long long nsel, selcap;
static int K;
static int adj (int u, int v) { long long b = (long long) u * nn + v; return (adjm[b >> 3] >> (b & 7)) & 1; }
static void setadj (int u, int v) { long long b = (long long) u * nn + v; adjm[b >> 3] |= (unsigned char) (1 << (b & 7)); }
static void lpush (int *head, int *cnt, int u, int v)
{
  pool = grow (pool, &poolcap, npool + 2, (long long) sizeof (int));
  pool[npool] = v; pool[npool + 1] = head[u];
  head[u] = (int) npool; cnt[u]++;
  npool += 2;
}
static int precol (int u) { return u < NPH; }
static void add_edge (int u, int v)
{
  if (u == v || adj (u, v)) return;
  setadj (u, v); setadj (v, u);
  if (!precol (u)) { lpush (adjh, adjn, u, v); degree[u]++; }
  if (!precol (v)) { lpush (adjh, adjn, v, u); degree[v]++; }
}
static void ra_alloc (void)
{
  long long n = nn + 1, m = ((long long) nn * nn + 7) / 8;
  adjm = grow (adjm, &adjcap, m + 1, 1); zero (adjm, m + 1);
  adjh = grow (adjh, &c_adjh, n, (long long) sizeof (int));
  adjn = grow (adjn, &c_adjn, n, (long long) sizeof (int));
  mlh = grow (mlh, &c_mlh, n, (long long) sizeof (int));
  mln = grow (mln, &c_mln, n, (long long) sizeof (int));
  degree = grow (degree, &degcap, n, (long long) sizeof (int));
  alias = grow (alias, &alcap, n, (long long) sizeof (int));
  color = grow (color, &colcap, n, (long long) sizeof (int));
  state = grow (state, &stcap, n, (long long) sizeof (int));
  cost = grow (cost, &costcap, n, (long long) sizeof (double));
  selstk = grow (selstk, &selcap, n, (long long) sizeof (int));
  npool = 0; nmv = 0; nsel = 0;
  { int u = 0;
    while (u < nn) {
      adjh[u] = -1; adjn[u] = 0; mlh[u] = -1; mln[u] = 0; cost[u] = 0;
      alias[u] = u; color[u] = precol (u) ? u : -1; state[u] = precol (u) ? N_PRE : N_INIT;
      degree[u] = precol (u) ? 1 << 28 : 0;
      u++;
    } }
}
static void build_graph (void)
{
  long long b = 0;
  while (b < nblk) {
    long long i = blks[b].to - 1, x;
    int lp = blks[b].loop, q = 0;
    double w = 1;
    while (q < lp) { w = w * 10; q++; }
    x = 0; while (x < words) { ltmp[x] = lout[b * words + x]; x++; }
    while (i >= blks[b].from) {
      struct ins *c = &code[i];
      int j;
      uses_defs (c);
      if (c->op == O_MOV && c->a >= 0 && c->d >= 0 && c->a != R_FP && c->a != R_ZERO) {
        CLR (ltmp, c->a);
        mvs = grow (mvs, &mvcap, nmv + 1, (long long) sizeof (struct mv));
        mvs[nmv].x = c->d; mvs[nmv].y = c->a; mvs[nmv].st = M_WL;
        lpush (mlh, mln, c->d, (int) nmv);
        lpush (mlh, mln, c->a, (int) nmv);
        nmv++;
      }
      j = 0;
      while (j < nd) {
        long long v = 0;
        int dv = dd[j];
        SET (ltmp, dv);
        while (v < words) {
          unsigned long long bits = ltmp[v];
          while (bits) {
            int t = 0;
            unsigned long long bb = bits & (~bits + 1);
            while (bb > 1) { bb >>= 1; t++; }
            add_edge (dv, (int) (v * 64 + t));
            bits &= bits - 1;
          }
          v++;
        }
        j++;
      }
      j = 0; while (j < nd) { CLR (ltmp, dd[j]); cost[dd[j]] += w; j++; }
      j = 0; while (j < nu) { SET (ltmp, uu[j]); cost[uu[j]] += w; j++; }
      i--;
    }
    b++;
  }
}
/* a node defined once, by an address of FP or a short constant, is cheap to spill (rematerialised) */
static int *nd2;
static unsigned char *ok;
static long long nd2cap, okcap;
static void remat_costs (void)
{
  long long i = 0;
  int u;
  nd2 = grow (nd2, &nd2cap, nn + 1, (long long) sizeof (int));
  ok = grow (ok, &okcap, nn + 1, 1);
  zero (nd2, (long long) (nn + 1) * (long long) sizeof (int));
  zero (ok, nn + 1);
  while (i < ncode) {
    int d = defreg (&code[i]);
    if (d >= VBASE && d < nn) { nd2[d]++; ok[d] = code[i].op == O_FPA || (code[i].op == O_LI && (code[i].sub == 0 || code[i].sub == 3)); }
    i++;
  }
  u = VBASE; while (u < nn) { if (nd2[u] == 1 && ok[u]) cost[u] = cost[u] * 0.25; u++; }
}
static int getalias (int u) { while (state[u] == N_COAL) u = alias[u]; return u; }
static int move_related (int u)
{
  int k = mlh[u];
  while (k >= 0) { int m = pool[k]; if (mvs[m].st == M_WL || mvs[m].st == M_ACTIVE) return 1; k = pool[k + 1]; }
  return 0;
}
static int active_adj (int u) { return state[u] != N_STACK && state[u] != N_COAL; }
static void enable_moves (int u)
{
  int k = mlh[u];
  while (k >= 0) { int m = pool[k]; if (mvs[m].st == M_ACTIVE) mvs[m].st = M_WL; k = pool[k + 1]; }
}
static void decrement (int u)
{
  int d;
  if (precol (u)) return;
  d = degree[u];
  degree[u] = d - 1;
  if (d == K) {
    int k = adjh[u];
    enable_moves (u);
    while (k >= 0) { int v = pool[k]; if (active_adj (v)) enable_moves (v); k = pool[k + 1]; }
    if (state[u] == N_SPL) state[u] = move_related (u) ? N_FRZ : N_SIMP;
  }
}
static int ok_george (int t, int r) { return degree[t] < K || precol (t) || adj (t, r); }
static int conservative (int u, int v)
{
  int k = adjh[u], n = 0;
  while (k >= 0) { int t = pool[k]; if (active_adj (t) && degree[t] >= K) n++; k = pool[k + 1]; }
  k = adjh[v];
  while (k >= 0) { int t = pool[k]; if (active_adj (t) && degree[t] >= K && !adj (t, u)) n++; k = pool[k + 1]; }
  return n < K;
}
static void add_worklist (int u)
{
  if (!precol (u) && state[u] == N_FRZ && !move_related (u) && degree[u] < K) state[u] = N_SIMP;
}
static void combine (int u, int v)
{
  int k;
  state[v] = N_COAL;
  alias[v] = u;
  k = mlh[v];
  while (k >= 0) { lpush (mlh, mln, u, pool[k]); k = pool[k + 1]; }
  enable_moves (v);
  k = adjh[v];
  while (k >= 0) {
    int t = pool[k];
    if (active_adj (t)) { add_edge (t, u); decrement (t); }
    k = pool[k + 1];
  }
  cost[u] += cost[v];
  if (nospill[v]) nospill[u] = 1;
  if (!precol (u) && degree[u] >= K && state[u] == N_FRZ) state[u] = N_SPL;
}
static void freeze_moves (int u)
{
  int k = mlh[u];
  while (k >= 0) {
    int m = pool[k];
    if (mvs[m].st == M_WL || mvs[m].st == M_ACTIVE) {
      int x = getalias (mvs[m].x), y = getalias (mvs[m].y), v;
      v = (y == getalias (u)) ? x : y;
      mvs[m].st = M_FROZEN;
      if (!precol (v) && state[v] == N_FRZ && !move_related (v) && degree[v] < K) state[v] = N_SIMP;
    }
    k = pool[k + 1];
  }
}
/* colours the graph: the number of nodes spilled (N_SPILLED) */
static int colour_graph (void)
{
  int u, spills = 0;
  u = VBASE;
  while (u < nn) {
    if (degree[u] >= K) state[u] = N_SPL;
    else if (move_related (u)) state[u] = N_FRZ;
    else state[u] = N_SIMP;
    u++;
  }
  while (1) {
    int done = 1;
    long long m;
    u = VBASE;
    while (u < nn) {
      if (state[u] == N_SIMP) {
        int k = adjh[u];
        state[u] = N_STACK;
        selstk[nsel++] = u;
        while (k >= 0) { int t = pool[k]; if (active_adj (t)) decrement (t); k = pool[k + 1]; }
        done = 0;
      }
      u++;
    }
    if (!done) continue;
    m = 0;
    while (m < nmv) {
      if (mvs[m].st == M_WL) {
        int x = getalias (mvs[m].x), y = getalias (mvs[m].y), a, bb;
        if (precol (y)) { a = y; bb = x; } else { a = x; bb = y; }
        done = 0;
        if (a == bb) { mvs[m].st = M_COAL; add_worklist (a); }
        else if (precol (bb) || adj (a, bb)) { mvs[m].st = M_CONSTR; add_worklist (a); add_worklist (bb); }
        else {
          int ok;
          if (precol (a)) {
            int k = adjh[bb];
            ok = (ALLOCM & (1LL << a)) != 0;
            while (k >= 0 && ok) { int t = pool[k]; if (active_adj (t) && !ok_george (t, a)) ok = 0; k = pool[k + 1]; }
          } else ok = conservative (a, bb);
          if (ok) { mvs[m].st = M_COAL; combine (a, bb); add_worklist (a); }
          else mvs[m].st = M_ACTIVE;
        }
        break;
      }
      m++;
    }
    if (!done) continue;
    u = VBASE;
    while (u < nn) { if (state[u] == N_FRZ) { state[u] = N_SIMP; freeze_moves (u); done = 0; break; } u++; }
    if (!done) continue;
    {
      int best = -1;
      double bc = 0;
      u = VBASE;
      while (u < nn) {
        if (state[u] == N_SPL) {
          double c = nospill[u] ? 1e30 : cost[u] / (degree[u] + 1);
          if (best < 0 || c < bc) { best = u; bc = c; }
        }
        u++;
      }
      if (best >= 0) { state[best] = N_SIMP; freeze_moves (best); continue; }
    }
    break;
  }
  while (nsel > 0) {
    int v = selstk[--nsel], k = adjh[v], ci;
    long long okc = ALLOCM;
    while (k >= 0) {
      int w = getalias (pool[k]);
      if (state[w] == N_COLORED || precol (w)) okc &= ~(1LL << color[w]);
      k = pool[k + 1];
    }
    ci = 0;
    while (ci < ncorder && !(okc & (1LL << corder[ci]))) ci++;
    if (ci == ncorder) { state[v] = N_SPILLED; spills++; }
    else { state[v] = N_COLORED; color[v] = corder[ci]; }
  }
  u = VBASE;
  while (u < nn) { if (state[u] == N_COAL) color[u] = color[getalias (u)]; u++; }
  return spills;
}

/* ---- spills: a cell's variable goes back to its cell, another to a slot of the frame's top (1000000 + its number) */
static long long *spslot;
static long long spcap, nspill;
static void nospill_mark (int t)
{
  nospill = grow (nospill, &nscap, VBASE + nvreg + 1, (long long) sizeof (int));
  nospill[t] = 1;
}
static int spilled (int r) { return r >= VBASE && r < nn && state[r] == N_SPILLED; }
static int *rdefs;
static long long rdefscap, *rmi, rmicap;
static int reload (int r)
{
  int t = newv ();
  long long m = rmi[getalias (r)];
  struct ins *l;
  if (m >= 0) { l = emit_ins (O_NOP); *l = old[m]; l->d = t; }
  else { l = emit_ins (O_LD); l->sub = WLD; l->d = t; l->a = R_FP; l->c = spslot[r]; }
  nospill_mark (t);
  return t;
}
static void rewrite_spills (void)
{
  long long i, n0 = ncode, k;
  int u;
  spslot = grow (spslot, &spcap, nn + 1, 8);
  u = VBASE;
  while (u < nn) {
    spslot[u] = 0;
    if (state[u] == N_COAL && state[getalias (u)] == N_SPILLED) state[u] = N_SPILLED;
    u++;
  }
  /* rematerialised, not stored: a class whose one definition is an address of FP or a short constant */
  rdefs = grow (rdefs, &rdefscap, nn + 1, (long long) sizeof (int));
  rmi = grow (rmi, &rmicap, nn + 1, 8);
  u = 0; while (u < nn) { rdefs[u] = 0; rmi[u] = -1; u++; }
  i = 0;
  while (i < n0) {
    int d = defreg (&code[i]);
    if (d >= 0 && spilled (d)) {
      int a = getalias (d);
      rdefs[a]++;
      if (code[i].op == O_FPA || (code[i].op == O_LI && (code[i].sub == 0 || code[i].sub == 3))) rmi[a] = i; else rmi[a] = -2;
    }
    i++;
  }
  u = 0; while (u < nn) { if (rdefs[u] != 1 || rmi[u] < 0) rmi[u] = -1; u++; }
  u = VBASE;
  while (u < nn) {
    if (state[u] == N_SPILLED && spslot[getalias (u)] == 0 && rmi[getalias (u)] < 0) {
      int a = getalias (u);
      long long c = 0;
      while (c < ncell) { if (cells[c].var == a && cells[c].size == WB) { spslot[a] = cells[c].off; break; } c++; }
      if (spslot[a] == 0) { nspill++; spslot[a] = 1000000 + nspill; }
    }
    u++;
  }
  u = VBASE; while (u < nn) { if (state[u] == N_SPILLED) spslot[u] = spslot[getalias (u)]; u++; }
  old = grow (old, &oldcap, n0 + 1, (long long) sizeof (struct ins));
  i = 0; while (i < n0) { old[i] = code[i]; i++; }
  ncode = 0;
  i = 0;
  while (i < n0) {
    struct ins c = old[i];
    struct ins *e;
    if (c.op == O_NOP || c.op == O_ROW || c.op == O_LABEL) { e = emit_ins (O_NOP); *e = c; i++; continue; }   /* (a fused one's old operands: no reload) */
    if (spilled (c.a)) { int t = reload (c.a); if (c.b == c.a) c.b = t; c.a = t; }
    if (spilled (c.b)) c.b = reload (c.b);
    if (defreg (&c) >= 0 && spilled (c.d) && rmi[getalias (c.d)] >= 0) { i++; continue; }
    if (defreg (&c) >= 0 && spilled (c.d)) {
      int t = newv (), dv = c.d;
      c.d = t;
      nospill_mark (t);
      e = emit_ins (O_NOP); *e = c;
      e = emit_ins (O_ST);
      e->sub = WB; e->a = t; e->b = R_FP; e->c = spslot[dv];
    } else { e = emit_ins (O_NOP); *e = c; }
    i++;
  }
  k = 0;
  while (k < ncell) { if (cells[k].var >= 0 && cells[k].var < nn && state[cells[k].var] == N_SPILLED) cells[k].var = -1; k++; }
}

/* ---- jumps, once registers are given (the ways between blocks stay the same):
   a jump to a jump goes to the second's label; a branch over a jump is the other branch to the
   jump's label; a jump to the label that follows, and code after a jump that no label reaches, go */
static long long *labat, labatcap;
static long long next_real (long long i)   /* the first instruction from i on that is not a NOP or a row */
{
  while (i < ncode && (code[i].op == O_NOP || code[i].op == O_ROW)) i++;
  return i;
}
static int falls_to (long long i, long long lab)   /* from i on, only NOPs, rows and labels up to label lab */
{
  while (i < ncode && (code[i].op == O_NOP || code[i].op == O_ROW || code[i].op == O_LABEL)) {
    if (code[i].op == O_LABEL && code[i].c == lab) return 1;
    i++;
  }
  return 0;
}
static long long lab_find (long long num)   /* the label's index, -1 if none */
{
  long long h;
  if (lhcap == 0) return -1;
  h = hix (num, lhcap);
  while (lhash[h] >= 0) { if (labs[lhash[h]].num == num) return lhash[h]; h = (h + 1) & (lhcap - 1); }
  return -1;
}
static int rg_of (int r) { return r >= VBASE ? color[r] : r; }
static long long final_label (long long lab)
{
  int n = 0;
  long long x;
  while (n < 8 && (x = lab_find (lab)) >= 0 && labat[x] >= 0) {
    long long k = labat[x];
    while (k < ncode && (code[k].op == O_NOP || code[k].op == O_ROW || code[k].op == O_LABEL)) k++;
    if (k >= ncode || code[k].op != O_JMP || code[k].c == lab) break;
    lab = code[k].c; n++;
  }
  return lab;
}
/* a loop's test also at its bottom: "L: test; branch out; body; jump L; out:" becomes
   "L: test; branch out; M: body; test; branch to M if not out; out:", M a label of ffopt's own (-1 - k)
   that ttpc never sees: the branch back is a number, the bytes back to M (made only where the body and the
   test have no part of a size not exact, nothing of ttpc's, and the branch reaches). The test: up to 16
   instructions of registers and loads, and rows. Where out is not past a jump back: the first jump back, and
   "jump out" after the branch back. ipos/iexact: from a measuring run of the code as it is. */
static long long *ipos, iposcap, *iexact, iexcap;
static int rotate_at (long long i)   /* the loop whose head is the label at i; 1 if made */
{
  long long k = i + 1, nt = 0, b = -1, j, x, n0 = ncode, out = 0;
  int jout = 0;
  if (nown >= 60) return 0;
  while (k < n0) {   /* the test: up to its last branch out (each of its branches goes out) */
    int op = code[k].op;
    if (op == O_NOP || op == O_ROW || (op == O_LABEL && code[k].sub)) { k++; continue; }
    /* (past 16: the test up to the last branch out seen, the rest the body's) */
    if (op == O_MOV || op == O_LI || op == O_FPA || op == O_BIN || op == O_BINI || op == O_UN || op == O_LD || op == O_FLG) { nt++; k++; if (nt > 16) break; continue; }
    if (op == O_BR && code[k].c >= 0 && (b < 0 || code[k].c == out)) { if (nt >= 16) break; out = code[k].c; b = k; nt++; k++; continue; }
    break;
  }
  if (b < 0) return 0;
  j = b + 1;
  while (j < n0 && !(code[j].op == O_JMP && code[j].c == code[i].c && falls_to (j + 1, code[b].c))) {
    if (code[j].op == O_LABEL && code[j].c == code[i].c) return 0;
    j++;
  }
  if (j >= n0) {   /* no jump back with the way out past it: the first jump back, and a jump out after the branch back */
    j = b + 1;
    while (j < n0 && !(code[j].op == O_JMP && code[j].c == code[i].c)) j++;
    if (j >= n0) return 0;
    jout = 1;
  }
  if (iexact[b] != iexact[i + 1] || iexact[j] != iexact[b + 1]) return 0;
  if ((ipos[j] - ipos[b + 1]) + (ipos[b] - ipos[i + 1]) + 64 > 3800) return 0;
  {
    long long lb = -1 - nown++;
    struct ins *e;
    old = grow (old, &oldcap, n0 + 1, (long long) sizeof (struct ins));
    x = 0; while (x < n0) { old[x] = code[x]; x++; }
    ncode = 0;
    x = 0; while (x <= b) { e = emit_ins (O_NOP); *e = old[x]; x++; }
    e = emit_ins (O_LABEL); e->c = lb; e->uses = old[i].uses;
    while (x < j) { e = emit_ins (O_NOP); *e = old[x]; x++; }
    x = i + 1; while (x < b) { e = emit_ins (O_NOP); *e = old[x]; if (e->op == O_LABEL) e->op = O_NOP; x++; }
    e = emit_ins (O_NOP); *e = old[b]; e->sub = negc[old[b].sub]; e->c = lb;
    if (jout) { e = emit_ins (O_JMP); e->c = old[b].c; }
    x = j + 1; while (x < n0) { e = emit_ins (O_NOP); *e = old[x]; x++; }
  }
  return 1;
}
static void measure (void);
static void rotate (void)
{
  long long i, n = 0, *heads = 0, hcap = 0, h;
  measure ();
  /* the heads, by their labels' numbers: indices move as loops are made */
  i = 0;
  while (i < ncode) { if (code[i].op == O_LABEL && code[i].c >= 0) { heads = grow (heads, &hcap, n + 1, 8); heads[n++] = code[i].c; } i++; }
  h = 0;
  while (h < n) {
    i = 0; while (i < ncode && !(code[i].op == O_LABEL && code[i].c == heads[h])) i++;
    if (i < ncode && rotate_at (i)) measure ();
    h++;
  }
}
/* a jump forward to a label nothing falls into and nothing else jumps to, its code up to a jump or exit of its own:
   that code where the jump was (a loop's body after its test, not after its increment) */
static int move_chain (long long i)
{
  long long L = code[i].c, li = -1, k, e, n = 0, n0 = ncode, x;
  struct ins *t;
  if (code[i].op != O_JMP || L < 0) return 0;
  k = 0;
  while (k < n0) {
    if ((code[k].op == O_JMP || code[k].op == O_BR) && code[k].c == L) n++;
    if (code[k].op == O_LABEL && code[k].c == L) li = k;
    k++;
  }
  if (n != 1 || li <= i) return 0;
  k = li - 1;
  while (k > i && (code[k].op == O_NOP || code[k].op == O_ROW)) k--;
  if (k <= i || (code[k].op != O_JMP && code[k].op != O_EXIT)) return 0;
  e = li + 1;
  while (e < n0 && code[e].op != O_JMP && code[e].op != O_EXIT && code[e].op != O_END) e++;
  if (e >= n0 || code[e].op == O_END || e - li > 400) return 0;
  old = grow (old, &oldcap, n0 + 1, (long long) sizeof (struct ins));
  x = 0; while (x < n0) { old[x] = code[x]; x++; }
  ncode = 0;
  x = 0; while (x < i) { t = emit_ins (O_NOP); *t = old[x]; x++; }
  x = li; while (x <= e) { t = emit_ins (O_NOP); *t = old[x]; x++; }
  x = i + 1; while (x < li) { t = emit_ins (O_NOP); *t = old[x]; x++; }
  x = e + 1; while (x < n0) { t = emit_ins (O_NOP); *t = old[x]; x++; }
  return 1;
}
static void jumps (void)
{
  long long i, l;
  int changed = 1, rounds = 0, moves = 0;
  labat = grow (labat, &labatcap, nlab + 1, 8);
  while (changed && rounds++ < 24) {
    changed = 0;
    l = 0; while (l < nlab) { labat[l] = -1; l++; }
    i = 0; while (i < ncode) { if (code[i].op == O_LABEL) { long long x = lab_find (code[i].c); if (x >= 0) labat[x] = i; } i++; }
    i = 0;
    while (i < ncode) {
      struct ins *c = &code[i];
      if (c->op == O_JMP || c->op == O_BR) {
        long long t = final_label (c->c);
        if (t != c->c) { c->c = t; changed = 1; }
      }
      if (c->op == O_BR && c->c >= 0) {   /* to a branch of the same test of the same registers: on where that one goes */
        long long x = lab_find (c->c), k;
        if (x >= 0 && labat[x] >= 0) {
          k = labat[x];
          while (k < ncode && (code[k].op == O_NOP || code[k].op == O_ROW || code[k].op == O_LABEL)) k++;
          if (k < ncode && code[k].op == O_BR && k != i && code[k].sub == c->sub && code[k].c >= 0 && code[k].c != c->c && !c->flg && !code[k].flg
              && rg_of (code[k].a) == rg_of (c->a) && rg_of (code[k].b) == rg_of (c->b) && code[k].bi == c->bi && code[k].bk == c->bk
              && code[k].mem == c->mem && code[k].md == c->md) { c->c = code[k].c; changed = 1; }
        }
      }
      if (c->op == O_BR) {
        long long j = next_real (i + 1);
        if (j < ncode && code[j].op == O_JMP && falls_to (j + 1, c->c)) {
          c->sub = negc[c->sub]; c->c = code[j].c; code[j].op = O_NOP; changed = 1;
        }
      }
      if (c->op == O_JMP && falls_to (i + 1, c->c)) { c->op = O_NOP; changed = 1; }
      if (c->op == O_JMP && moves < 16 && move_chain (i)) { moves++; changed = 1; break; }
      if (c->op == O_JMP || c->op == O_EXIT) {
        long long j = i + 1;
        while (j < ncode && code[j].op != O_LABEL && code[j].op != O_END) {
          if (code[j].op != O_NOP && code[j].op != O_ROW) { code[j].op = O_NOP; changed = 1; }
          j++;
        }
      }
      i++;
    }
  }
}

/* ---- the frame: the callee-saved registers taken and the spill slots on its top, the C layer's frame below them */
static long long E;               /* the top's bytes */
static long long nsave;
static int saved[16];
static long long fpoff (long long off)
{
  if (off >= 1000000) return -WB * (nsave + (off - 1000000));
  if (off < 0) return off - E;
  return off;
}

/* ---- the verifiers (ffopt-check) */
static int checking;
static void vfail (char *m, long long i)
{
  char buf[200];
  long long n = 0, k = 0;
  char *p = "verify: ";
  while (p[k]) buf[n++] = p[k++];
  k = 0; while (m[k] && n < 150) buf[n++] = m[k++];
  buf[n++] = ' ';
  { char t[24]; int l = 0; long long v = i; if (v < 0) v = -v; do { t[l++] = (char) ('0' + v % 10); v /= 10; } while (v); while (l) buf[n++] = t[--l]; }
  buf[n] = 0;
  stop (buf);
}
/* the IR: every register used is defined on every way to the use (the target's registers: always) */
static void verify_ir (void)
{
  long long b, w;
  int changed = 1;
  unsigned long long *din = alloc ((nblk * words + 1) * 8), *cur2 = alloc ((words + 1) * 8);
  b = 0;
  while (b < nblk) { w = 0; while (w < words) { din[b * words + w] = b == 0 ? 0 : ~0ULL; w++; } b++; }
  while (changed) {
    changed = 0;
    b = 0;
    while (b < nblk) {
      long long i;
      int k;
      w = 0; while (w < words) { cur2[w] = din[b * words + w]; w++; }
      i = blks[b].from;
      while (i < blks[b].to) { int j = 0; uses_defs (&code[i]); while (j < nd) { SET (cur2, dd[j]); j++; } i++; }
      k = 0;
      while (k < blks[b].nsucc) {
        unsigned long long *s = din + (long long) blks[b].succ[k] * words;
        w = 0; while (w < words) { unsigned long long nv = s[w] & cur2[w]; if (nv != s[w]) { s[w] = nv; changed = 1; } w++; }
        k++;
      }
      b++;
    }
  }
  b = 0;
  while (b < nblk) {
    long long i;
    w = 0; while (w < words) { cur2[w] = din[b * words + w]; w++; }
    i = blks[b].from;
    while (i < blks[b].to) {
      int j = 0;
      uses_defs (&code[i]);
      while (j < nu) { if (uu[j] >= VBASE && !BIT (cur2, uu[j])) vfail ("a register used where it may not be defined: instruction", i); j++; }
      j = 0; while (j < nd) { SET (cur2, dd[j]); j++; }
      i++;
    }
    b++;
  }
}
/* arm's flags' chain, in the final code: each reader of the flags has its setter before it, with only instructions
   that keep the flags between (moves, constants, loads, stores, addresses of FP, labels no jump goes to) */
static int lab_jumped (long long n) { long long k = 0; while (k < ncode) { if ((code[k].op == O_JMP || code[k].op == O_BR) && code[k].c == n) return 1; k++; } return 0; }
static void verify_flags (void)
{
  long long i = 0;
  while (i < ncode) {
    struct ins *c = &code[i];
    int need = -1;   /* 0 a carry (ADDS, SUBS), 1 a low word's compare (CMP), 2 a pair's (SBCS, CMPEQ) */
    if (c->op == O_FLG && (c->sub == F_ADC || c->sub == F_SBC)) need = 0;
    else if (c->op == O_FLG && (c->sub == F_SBCS || c->sub == F_CMPEQ)) need = 1;
    else if ((c->op == O_FLG && c->sub == F_SET) || (c->op == O_BR && c->flg)) need = 2;
    if (need >= 0) {
      long long k = i - 1;
      struct ins *e;
      while (k >= 0 && (code[k].op == O_NOP || code[k].op == O_ROW || code[k].op == O_MOV || code[k].op == O_LI || code[k].op == O_LD
                        || code[k].op == O_ST || code[k].op == O_FPA || (code[k].op == O_LABEL && !lab_jumped (code[k].c)))) k--;
      if (k < 0) vfail ("flags read with no setter: instruction", i);
      e = &code[k];
      if (e->op != O_FLG || (need == 0 && e->sub != F_ADDS && e->sub != F_SUBS) || (need == 1 && e->sub != F_CMP)
          || (need == 2 && e->sub != F_SBCS && e->sub != F_CMPEQ)) vfail ("flags read past another setter: instruction", i);
    }
    i++;
  }
}
/* the allocation: from the final code's own liveness, no two values live at once share a register, none lives across what clobbers its register */
static int rg (int r) { return r >= VBASE ? color[r] : r; }
static void verify_alloc (void)
{
  long long b = 0, x;
  liveness ();
  while (b < nblk) {
    long long i = blks[b].to - 1;
    x = 0; while (x < words) { ltmp[x] = lout[b * words + x]; x++; }
    while (i >= blks[b].from) {
      struct ins *c = &code[i];
      int j;
      uses_defs (c);
      j = 0;
      while (j < nd) {
        int dv = dd[j], cd = rg (dv);
        long long v;
        if (dv >= VBASE && (cd < 0 || !(ALLOCM & (1LL << cd)))) vfail ("a register without a colour: instruction", i);
        v = 0;
        while (v < nreg) {
          if (BIT (ltmp, v) && v != dv && !(c->op == O_MOV && v == c->a) && rg ((int) v) == cd) {
            /* defined by this same instruction (a pass's several) is no conflict */
            int q = 0, same = 0;
            while (q < nd) { if (dd[q] == v) same = 1; q++; }
            if (!same) vfail ("two values live at once in one register: instruction", i);
          }
          v++;
        }
        j++;
      }
      if (c->op == O_PASS) {
        long long v = VBASE;
        while (v < nreg) {
          if (BIT (ltmp, v) && (c->clob & (1LL << rg ((int) v)))) {
            int q = 0, same = 0;
            while (q < nd) { if (dd[q] == v) same = 1; q++; }
            if (!same) vfail ("a value lives across what clobbers its register: instruction", i);
          }
          v++;
        }
      }
      j = 0; while (j < nd) { CLR (ltmp, dd[j]); j++; }
      j = 0; while (j < nu) { SET (ltmp, uu[j]); j++; }
      i--;
    }
    b++;
  }
}

/* ---- emission (riscv64): instructions in ttpc's order, the destination last */
static char *ldname (int sz)
{
  switch (sz) { case 1: return "lbu"; case 2: return "lhu"; case 4: return "lwu"; case 9: return "lb"; case 10: return "lh"; case 12: return "lw"; }
  return "ld";
}
static char *stname (int sz) { return sz == 1 ? "sb" : sz == 2 ? "sh" : sz == 4 ? "sw" : "sd"; }
/* a constant in the C layer's own form (its value may be the pass's, an address: its form, so its bytes, never chosen here) */
static void rv_li (int dr, long long c, int form)
{
  if (form == 2) ins2 ("cc_li_big", c, dr);
  else if (form == 1) ins2 ("li32", c, dr);
  else if (fits12 (c)) ins3 ("addi", c, R_ZERO, dr);
  else if (c >= -2147483647LL - 1 && c <= 2147481599LL) ins2 ("li32", c, dr);
  else ins2 ("cc_li_big", c, dr);
}
static int rv_addr (int base, long long *off)
{
  if (fits12 (*off)) return base;
  rv_li (R_SCR, *off, 0);
  ins3 ("add", base, R_SCR, R_SCR);
  *off = 0;
  return R_SCR;
}
static long long spnow;           /* bytes below FP where sp is now, -1 where not known */
static long long spbound;         /* sp is at least this many bytes below FP */
static void rv_sp (long long p)
{
  if (spnow == p) return;
  spbound = p;
  if (fits12 (-p)) ins3 ("addi", -p, R_FP, R_SP);
  else { rv_li (R_SCR, -p, 0); ins3 ("add", R_SCR, R_FP, R_SP); }
  spnow = p;
}
static void rv_restore (void)
{
  long long k = 0;
  while (k < nsave) { ins3 ("ld", -8 * (k + 1), R_FP, saved[k]); k++; }
}
static void rv_bin (int op, int dr, int ar, int br)
{
  switch (op) {
  case B_ADD: ins3 ("add", br, ar, dr); break;
  case B_SUB: ins3 ("sub", br, ar, dr); break;
  case B_MUL: ins3 ("mul", br, ar, dr); break;
  case B_DIV: ins3 ("div", br, ar, dr); break;
  case B_DIVU: ins3 ("divu", br, ar, dr); break;
  case B_REM: ins3 ("rem", br, ar, dr); break;
  case B_REMU: ins3 ("remu", br, ar, dr); break;
  case B_AND: ins3 ("and", br, ar, dr); break;
  case B_OR: ins3 ("or", br, ar, dr); break;
  case B_XOR: ins3 ("xor", br, ar, dr); break;
  case B_SHL: ins3 ("sll", br, ar, dr); break;
  case B_SHR: ins3 ("srl", br, ar, dr); break;
  case B_SAR: ins3 ("sra", br, ar, dr); break;
  case B_EQ: ins3 ("sub", br, ar, dr); ins3 ("sltiu", 1, dr, dr); break;
  case B_NE: ins3 ("sub", br, ar, dr); ins3 ("sltu", dr, R_ZERO, dr); break;
  case B_LT: ins3 ("slt", br, ar, dr); break;
  case B_LTU: ins3 ("sltu", br, ar, dr); break;
  case B_GT: ins3 ("slt", ar, br, dr); break;
  case B_GTU: ins3 ("sltu", ar, br, dr); break;
  case B_LE: ins3 ("slt", ar, br, dr); ins3 ("xori", 1, dr, dr); break;
  case B_LEU: ins3 ("sltu", ar, br, dr); ins3 ("xori", 1, dr, dr); break;
  case B_GE: ins3 ("slt", br, ar, dr); ins3 ("xori", 1, dr, dr); break;
  case B_GEU: ins3 ("sltu", br, ar, dr); ins3 ("xori", 1, dr, dr); break;
  }
}
static void rv_bini (int op, int dr, int ar, long long k)
{
  switch (op) {
  case B_ADD: ins3 ("addi", k, ar, dr); break;
  case B_AND: ins3 ("andi", k, ar, dr); break;
  case B_OR: ins3 ("ori", k, ar, dr); break;
  case B_XOR: ins3 ("xori", k, ar, dr); break;
  case B_SHL: ins3 ("slli", k, ar, dr); break;
  case B_SHR: ins3 ("srli", k, ar, dr); break;
  case B_SAR: ins3 ("srai", k, ar, dr); break;
  case B_LT: ins3 ("slti", k, ar, dr); break;
  case B_LTU: ins3 ("sltiu", k, ar, dr); break;
  }
}
static void rv_un (int op, int dr, int ar)
{
  switch (op) {
  case U_NEG: ins3 ("sub", ar, R_ZERO, dr); break;
  case U_INV: ins3 ("xori", -1, ar, dr); break;
  case U_BOOL: ins3 ("sltu", ar, R_ZERO, dr); break;
  case U_NOT: ins3 ("sltiu", 1, ar, dr); break;
  case U_I8: ins3 ("slli", 56, ar, dr); ins3 ("srai", 56, dr, dr); break;
  case U_I16: ins3 ("slli", 48, ar, dr); ins3 ("srai", 48, dr, dr); break;
  case U_I32: ins3 ("addiw", 0, ar, dr); break;
  case U_U8: ins3 ("andi", 255, ar, dr); break;
  case U_U16: ins3 ("slli", 48, ar, dr); ins3 ("srli", 48, dr, dr); break;
  case U_U32: ins3 ("slli", 32, ar, dr); ins3 ("srli", 32, dr, dr); break;
  }
}
static char *brname[NB];
/* the most bytes up to each instruction (ipos) and label (mlabpos; ffopt's own: mownpos), from the measuring run;
   the parts of a size not exact before each (iexact, mownex) */
static long long *mlabpos, mlabcap, mlabn, mownpos[64], mownex[64], *mlabex, mlabexcap;
static char *shortb;          /* the branches made short (the label in reach by the first measure), where use_short */
static long long shortcap;
static int use_short;
static void mlabel (long long n)
{
  long long x;
  if (n < 0) { if (-1 - n < 64) { mownpos[-1 - n] = mpos; mownex[-1 - n] = minexact; } return; }
  x = lab_find (n);
  if (x >= 0 && x < mlabn) { mlabpos[x] = mpos; mlabex[x] = minexact; }
}
static long long labpos (long long n)
{
  long long x;
  if (n < 0) return -1 - n < 64 ? mownpos[-1 - n] : -1;
  x = lab_find (n);
  return x >= 0 && x < mlabn ? mlabpos[x] : -1;
}
static long long labex (long long n)   /* the parts of a size not exact before a label of ttpc's (-1 not placed) */
{
  long long x = lab_find (n);
  return x >= 0 && x < mlabn && mlabpos[x] >= 0 ? mlabex[x] : -1;
}
static char *brname_b[NB], *rawbr[NB];
static void emit_rv (void)
{
  long long i = 0;
  brname[B_EQ] = "cc_jeqrr"; brname[B_NE] = "cc_jnerr"; brname[B_LT] = "cc_jltrr"; brname[B_LTU] = "cc_jlturr";
  brname[B_GT] = "cc_jgtrr"; brname[B_GTU] = "cc_jgturr"; brname[B_LE] = "cc_jlerr"; brname[B_LEU] = "cc_jleurr";
  brname[B_GE] = "cc_jgerr"; brname[B_GEU] = "cc_jgeurr";
  brname_b[B_EQ] = "cc_jeqrr_b"; brname_b[B_NE] = "cc_jnerr_b"; brname_b[B_LT] = "cc_jltrr_b"; brname_b[B_LTU] = "cc_jlturr_b";
  brname_b[B_GT] = "cc_jgtrr_b"; brname_b[B_GTU] = "cc_jgturr_b"; brname_b[B_LE] = "cc_jlerr_b"; brname_b[B_LEU] = "cc_jleurr_b";
  brname_b[B_GE] = "cc_jgerr_b"; brname_b[B_GEU] = "cc_jgeurr_b";
  rawbr[B_EQ] = "beq"; rawbr[B_NE] = "bne"; rawbr[B_LT] = "blt"; rawbr[B_LTU] = "bltu"; rawbr[B_GE] = "bge"; rawbr[B_GEU] = "bgeu";
  spnow = 0; spbound = 0;
  if (measuring) { ipos = grow (ipos, &iposcap, ncode + 1, 8); iexact = grow (iexact, &iexcap, ncode + 1, 8); }
  while (i < ncode) {
    struct ins *c = &code[i];
    int dr = c->d >= 0 ? rg (c->d) : -1, ar = c->a >= 0 ? rg (c->a) : -1, br = c->b >= 0 ? rg (c->b) : -1;
    /* sp is home (FP - maxdepth - E) at every label: set back before a jump and a label after a call moved it */
    if ((c->op == O_BR || c->op == O_JMP || (c->op == O_LABEL && !c->sub)) && spnow != maxdepth + E) rv_sp (maxdepth + E);
    if (measuring) { ipos[i] = mpos; iexact[i] = minexact; }
    switch (c->op) {
    case O_ROW: out_rec (recs[c->rec]); break;
    case O_LABEL: out_label (c->c); break;   /* sp home on every way in */
    case O_ENTRY: {
      long long k = 0;
      rv_sp (maxdepth + E);
      while (k < nsave) { ins3 ("sd", -8 * (k + 1), saved[k], R_FP); k++; }
      break;
    }
    case O_MOV: if (dr != ar) ins3 ("addi", 0, ar, dr); break;
    case O_LI: rv_li (dr, c->c, c->sub); break;
    case O_FPA: {
      long long o = fpoff (c->c);
      if (fits12 (o)) ins3 ("addi", o, R_FP, dr);
      else { rv_li (dr, o, 0); ins3 ("add", R_FP, dr, dr); }
      break;
    }
    case O_BIN: rv_bin (c->sub, dr, ar, br); break;
    case O_BINI: rv_bini (c->sub, dr, ar, c->c); break;
    case O_UN: rv_un (c->sub, dr, ar); break;
    case O_LD: {
      long long o = ar == R_FP ? fpoff (c->c) : c->c;
      int base;
      if (ar == R_FP && o < -spbound) rv_sp (maxdepth + E);
      base = rv_addr (ar, &o);
      ins3 (ldname (c->sub), o, base, dr);
      break;
    }
    case O_ST: {
      long long o = br == R_FP ? fpoff (c->c) : c->c;
      int base;
      if (br == R_FP && o < -spbound) rv_sp (maxdepth + E);
      base = rv_addr (br, &o);
      ins3 (stname (c->sub), o, ar, base);
      break;
    }
    case O_BR:
      if (c->c < 0) {   /* to a label of ffopt's own: the bytes to it as a number (short, or the other branch over a jal) */
        long long off = measuring ? 0 : mownpos[-1 - c->c] - ipos[i];
        int x = ar, y = br, sub = c->sub;
        if (!(use_short && shortb[i])) sub = negc[sub];
        if (sub == B_GT || sub == B_GTU || sub == B_LE || sub == B_LEU) { x = br; y = ar; sub = sub == B_GT ? B_LT : sub == B_GTU ? B_LTU : sub == B_LE ? B_GE : B_GEU; }
        if (use_short && shortb[i]) ins3 (rawbr[sub], off, y, x);
        else { ins3 (rawbr[sub], 8, y, x); ins2 ("jal", off - 4, R_ZERO); }
        break;
      }
      iop[0] = ar; itag[0] = 0; iop[1] = c->c; itag[1] = 1; iop[2] = br; itag[2] = 0;
      out_ins (use_short && shortb[i] ? brname_b[c->sub] : brname[c->sub], 3);
      break;
    case O_JMP:
      if (c->c < 0) { ins2 ("jal", measuring ? 0 : mownpos[-1 - c->c] - ipos[i], R_ZERO); break; }
      iop[0] = c->c; itag[0] = 1; out_ins ("cc_jmp", 1); break;
    case O_EXIT: rv_restore (); iop[0] = c->c; itag[0] = 1; out_ins ("cc_jmp", 1); break;
    case O_END: rv_restore (); break;
    case O_PASS: {
      long long k = 0;
      if (c->sp) rv_sp (c->c + E);
      if (c->sub == 1) ins0 ("ecall");
      else while (k < c->nrec) { out_rec (recs[c->rec + k]); k++; }
      break;
    }
    }
    i++;
  }
}

/* ---- aarch64 (targ_abi 2): the same IR, its own instructions; registers by number (31: xzr in register forms) */
static void ins4 (char *name, long long a, long long b, long long c, long long d) { iop[0] = a; iop[1] = b; iop[2] = c; iop[3] = d; itag[0] = itag[1] = itag[2] = itag[3] = 0; out_ins (name, 4); }
static int acond[NB];   /* the condition codes of a OP b after subs (a - b) */
static void a_li (int dr, long long c, int form)
{
  if (form == 2) ins2 ("cc_li_big", c, dr);
  else if (form == 0 && c >= 0 && c < 65536) ins3 ("movz", 0, c, dr);
  else if (form == 0 && c < 0 && c >= -65536) ins3 ("movn", 0, ~c, dr);
  else if (c >= 0 && c <= 4294967295LL) ins2 ("cc_li_pos32", c, dr);
  else if (c < 0 && c >= -4294967296LL) ins2 ("cc_li_neg32", c, dr);
  else ins2 ("cc_li_big", c, dr);
}
static void a_mov (int dr, int ar) { if (dr != ar) ins3 ("orr", ar, 31, dr); }
static void a_addi (int dr, int ar, long long k)   /* dr = ar + k; ar may be FP, never xzr */
{
  if (k >= 0 && k < 4096) ins3 ("addi", k, ar, dr);
  else if (k < 0 && k > -4096) ins3 ("subi", -k, ar, dr);
  else { a_li (R_SCR, k, 0); ins3 ("add", R_SCR, ar, dr); }
}
static long long a_spnow, a_spbound;
static void a_sp (long long p)   /* sp = FP - p */
{
  if (a_spnow == p) return;
  a_spbound = p;
  if (p >= 0 && p < 4096) ins3 ("subi", p, R_FP, 31);
  else { a_li (R_SCR, p, 0); iop[0] = R_SCR; iop[1] = 3; iop[2] = 0; iop[3] = R_FP; iop[4] = 31; itag[0] = itag[1] = itag[2] = itag[3] = itag[4] = 0; out_ins ("sub.ext", 5); }
  a_spnow = p;
}
static char *a_ldn (int sz) { switch (sz) { case 1: return "ldrb"; case 2: return "ldrh"; case 4: return "ldrw"; case 9: return "ldrsb"; case 10: return "ldrsh"; case 12: return "ldrsw"; } return "ldr"; }
static char *a_stn (int sz) { return sz == 1 ? "strb" : sz == 2 ? "strh" : sz == 4 ? "strw" : "str"; }
static void a_mem (char *name, int sz, int reg, int base, long long off)   /* name's scaled form, ldur/stur's unscaled, or through x15 */
{
  int b = sz & 7; char u[16]; int i = 0, j = 0;
  if (b == 0) b = 8;
  if (off >= 0 && off < 4096LL * b && off % b == 0) { ins3 (name, off, base, reg); return; }
  u[j++] = name[i++]; u[j++] = name[i++]; u[j++] = 'u'; while (name[i]) u[j++] = name[i++]; u[j] = 0;
  if (off >= -256 && off < 256) { ins3 (u, off, base, reg); return; }
  if (base == R_FP) {   /* below FP's reach: from sp, a_spnow bytes below FP (never above what is read: the callers set sp first) */
    long long k = off + a_spnow;
    if (k >= 0 && k < 4096LL * b && k % b == 0) { ins3 (name, k, 31, reg); return; }
    if (k >= -256 && k < 256) { ins3 (u, k, 31, reg); return; }
  }
  a_li (R_SCR, off, 0); ins3 ("add", R_SCR, base, R_SCR); ins3 (name, 0, R_SCR, reg);
}
static void a_bin (int op, int dr, int ar, int br)
{
  switch (op) {
  case B_ADD: ins3 ("add", br, ar, dr); break;
  case B_SUB: ins3 ("sub", br, ar, dr); break;
  case B_MUL: ins4 ("madd", br, 31, ar, dr); break;
  case B_DIV: ins3 ("sdiv", br, ar, dr); break;
  case B_DIVU: ins3 ("udiv", br, ar, dr); break;
  case B_REM: ins3 ("sdiv", br, ar, R_SCR); ins4 ("msub", br, ar, R_SCR, dr); break;
  case B_REMU: ins3 ("udiv", br, ar, R_SCR); ins4 ("msub", br, ar, R_SCR, dr); break;
  case B_AND: ins3 ("and", br, ar, dr); break;
  case B_OR: ins3 ("orr", br, ar, dr); break;
  case B_XOR: ins3 ("eor", br, ar, dr); break;
  case B_SHL: ins3 ("lslv", br, ar, dr); break;
  case B_SHR: ins3 ("lsrv", br, ar, dr); break;
  case B_SAR: ins3 ("asrv", br, ar, dr); break;
  default: ins3 ("subs", br, ar, 31); ins4 ("csinc", 31, acond[op] ^ 1, 31, dr); break;
  }
}
static void a_bini (int op, int dr, int ar, long long k)
{
  if (ar == 31) { a_li (R_SCR, 0, 0); ar = R_SCR; }   /* xzr is sp in the immediate forms */
  switch (op) {
  case B_ADD: a_addi (dr, ar, k); return;
  case B_SHL: ins4 ("ubfm", (64 - k) & 63, 63 - k, ar, dr); return;
  case B_SHR: ins4 ("ubfm", k, 63, ar, dr); return;
  case B_SAR: ins4 ("sbfm", k, 63, ar, dr); return;
  case B_LT: case B_LTU:
    if (k >= 0 && k < 4096) { ins3 ("subsi", k, ar, 31); ins4 ("csinc", 31, acond[op] ^ 1, 31, dr); return; }
    break;
  }
  a_li (R_SCR, k, 0); a_bin (op, dr, ar, R_SCR);
}
static void a_un (int op, int dr, int ar)
{
  switch (op) {
  case U_NEG: ins3 ("sub", ar, 31, dr); break;
  case U_INV: ins3 ("orn", ar, 31, dr); break;
  case U_BOOL: ins3 ("subs", 31, ar, 31); ins4 ("csinc", 31, 0, 31, dr); break;   /* ne: csinc on eq */
  case U_NOT: ins3 ("subs", 31, ar, 31); ins4 ("csinc", 31, 1, 31, dr); break;
  case U_I8: ins4 ("sbfm", 0, 7, ar, dr); break;
  case U_I16: ins4 ("sbfm", 0, 15, ar, dr); break;
  case U_I32: ins4 ("sbfm", 0, 31, ar, dr); break;
  case U_U8: ins4 ("ubfm", 0, 7, ar, dr); break;
  case U_U16: ins4 ("ubfm", 0, 15, ar, dr); break;
  case U_U32: ins4 ("ubfm", 0, 31, ar, dr); break;
  }
}
static void a_restore (void) { long long k = 0; while (k < nsave) { a_mem ("ldr", 8, saved[k], R_FP, -8 * (k + 1)); k++; } }
static void emit_a64 (void)
{
  long long i = 0;
  acond[B_EQ] = 0; acond[B_NE] = 1; acond[B_GEU] = 2; acond[B_LTU] = 3; acond[B_GTU] = 8; acond[B_LEU] = 9;
  acond[B_GE] = 10; acond[B_LT] = 11; acond[B_GT] = 12; acond[B_LE] = 13;
  brname[B_EQ] = "cc_jeqrr"; brname[B_NE] = "cc_jnerr"; brname[B_LT] = "cc_jltrr"; brname[B_LTU] = "cc_jlturr";
  brname[B_GT] = "cc_jgtrr"; brname[B_GTU] = "cc_jgturr"; brname[B_LE] = "cc_jlerr"; brname[B_LEU] = "cc_jleurr";
  brname[B_GE] = "cc_jgerr"; brname[B_GEU] = "cc_jgeurr";
  a_spnow = 0; a_spbound = 0;
  if (measuring) { ipos = grow (ipos, &iposcap, ncode + 1, 8); iexact = grow (iexact, &iexcap, ncode + 1, 8); }
  while (i < ncode) {
    struct ins *c = &code[i];
    int dr = c->d >= 0 ? rg (c->d) : -1, ar = c->a >= 0 ? rg (c->a) : -1, br = c->b >= 0 ? rg (c->b) : -1;
    if ((c->op == O_BR || c->op == O_JMP || (c->op == O_LABEL && !c->sub)) && a_spnow != maxdepth + E) a_sp (maxdepth + E);
    if (measuring) { ipos[i] = mpos; iexact[i] = minexact; }
    switch (c->op) {
    case O_ROW: out_rec (recs[c->rec]); break;
    case O_LABEL: out_label (c->c); break;
    case O_ENTRY: { long long k = 0; a_sp (maxdepth + E); while (k < nsave) { a_mem ("str", 8, saved[k], R_FP, -8 * (k + 1)); k++; } break; }
    case O_MOV: a_mov (dr, ar); break;
    case O_LI: a_li (dr, c->c, c->sub); break;
    case O_FPA: {   /* FP - p; past subi's reach from sp, a_spnow bytes below FP */
      long long o = fpoff (c->c), k = o + a_spnow;
      if (o <= -4096 && k >= 0 && k < 4096) ins3 ("addi", k, 31, dr); else a_addi (dr, R_FP, o);
      break;
    }
    case O_BIN:
      if (c->shk) {   /* shift, rm, amount, rn, rd */
        static char *shn[] = { "add.sh", "sub.sh", 0, 0, 0, 0, 0, "and.sh", "orr.sh", "eor.sh" };
        iop[0] = c->shk - 1; iop[1] = br; iop[2] = c->sha; iop[3] = ar; iop[4] = dr; itag[0] = itag[1] = itag[2] = itag[3] = itag[4] = 0;
        out_ins (shn[c->sub], 5);
        break;
      }
      a_bin (c->sub, dr, ar, br); break;
    case O_BINI: a_bini (c->sub, dr, ar, c->c); break;
    case O_UN: a_un (c->sub, dr, ar); break;
    case O_LD: {
      long long o = ar == R_FP ? fpoff (c->c) : c->c;
      if (br >= 0) {   /* [a, b] or [a, b << the size's bits]: rm, option (lsl), scale, rn, rt */
        char nm[16]; char *s0 = a_ldn (c->sub); int q = 0;
        while (s0[q]) { nm[q] = s0[q]; q++; }
        nm[q++] = '.'; nm[q++] = 'r'; nm[q++] = 'e'; nm[q++] = 'g'; nm[q] = 0;
        iop[0] = br; iop[1] = 3; iop[2] = c->sha; iop[3] = ar; iop[4] = dr; itag[0] = itag[1] = itag[2] = itag[3] = itag[4] = 0;
        out_ins (nm, 5);
        break;
      }
      if (ar == R_FP && o < -a_spbound) a_sp (maxdepth + E);
      a_mem (a_ldn (c->sub), c->sub, dr, ar, o);
      break;
    }
    case O_ST: {
      long long o = br == R_FP ? fpoff (c->c) : c->c;
      if (br == R_FP && o < -a_spbound) a_sp (maxdepth + E);
      a_mem (a_stn (c->sub), c->sub, ar, br, o);
      break;
    }
    case O_BR:
      if (c->c < 0) {   /* to a label of ffopt's own: subs, then b.cond with the bytes to it */
        long long off = measuring ? 0 : mownpos[-1 - c->c] - ipos[i];
        static char *bn[14] = { "b.eq", "b.ne", "b.hs", "b.lo", "b.mi", "b.pl", "b.vs", "b.vc", "b.hi", "b.ls", "b.ge", "b.lt", "b.gt", "b.le" };
        if (c->bi) ins3 ("subsi", c->bk, ar, 31); else ins3 ("subs", br, ar, 31);
        iop[0] = off - 4; itag[0] = 0; out_ins (bn[acond[c->sub]], 1);
        break;
      }
      if (c->bi) { a_li (R_SCR, c->bk, 0); br = R_SCR; }   /* (ttpc's label: its branch macros compare registers) */
      iop[0] = ar; itag[0] = 0; iop[1] = c->c; itag[1] = 1; iop[2] = br; itag[2] = 0;
      out_ins (brname[c->sub], 3);
      break;
    case O_JMP:
      if (c->c < 0) { iop[0] = measuring ? 0 : mownpos[-1 - c->c] - ipos[i]; itag[0] = 0; out_ins ("b", 1); break; }
      iop[0] = c->c; itag[0] = 1; out_ins ("cc_jmp", 1); break;
    case O_EXIT: a_restore (); iop[0] = c->c; itag[0] = 1; out_ins ("cc_jmp", 1); break;
    case O_END: a_restore (); break;
    case O_PASS: {
      long long k = 0;
      if (c->sp) a_sp (c->c + E);
      if (c->sub == 1) { iop[0] = 0; itag[0] = 0; out_ins ("svc", 1); }
      else while (k < c->nrec) { out_rec (recs[c->rec + k]); k++; }
      break;
    }
    }
    i++;
  }
}


/* ---- x86_64 (targ_abi 3): the same IR, two operands (AT&T order, the destination last); registers by number (32: zero,
   never a register); no scratch: a shift's count goes to rcx, a division's dividend to rax (both clobbered, uses_defs),
   and what moves there first is the result's register, free until the end (it is not the operation's other operand) */
static int fits32 (long long c) { return c >= -2147483647LL - 1 && c <= 2147483647LL; }
static int xcc[NB];     /* the condition codes of a OP b after cmpq b a (a - b): o no b ae e ne be a s ns p np l ge le g */
static char *xjn[16] = { "jo", "jno", "jb", "jae", "je", "jne", "jbe", "ja", "js", "jns", "jp", "jnp", "jl", "jge", "jle", "jg" };
static char *xjn8[16] = { "jo.8", "jno.8", "jb.8", "jae.8", "je.8", "jne.8", "jbe.8", "ja.8", "js.8", "jns.8", "jp.8", "jnp.8", "jl.8", "jge.8", "jle.8", "jg.8" };
static char *xset[16] = { "seto", "setno", "setb", "setae", "sete", "setne", "setbe", "seta", "sets", "setns", "setp", "setnp", "setl", "setge", "setle", "setg" };
static int xswap[NB];   /* the condition with its operands swapped */
static void ins1 (char *name, long long a) { iop[0] = a; itag[0] = 0; out_ins (name, 1); }
static void ins5 (char *name, long long a, long long b, long long c, long long d, long long e) { iop[0] = a; iop[1] = b; iop[2] = c; iop[3] = d; iop[4] = e; itag[0] = itag[1] = itag[2] = itag[3] = itag[4] = 0; out_ins (name, 5); }
/* x86_64's IR checked before the emitter: what it cannot make without a scratch register */
static int x_ok (void)
{
  long long i = 0;
  while (i < ncode) {
    struct ins *c = &code[i];
    if ((c->op == O_LD || c->op == O_ST || c->op == O_FPA || c->op == O_BINI) && !fits32 (c->c)) return 0;
    if (c->op == O_LD && c->b >= 0 && (c->b == R_SP || c->b == R_ZERO || c->a == R_ZERO || c->sha > 3)) return 0;
    if (c->op == O_BINI && !(c->sub == B_ADD || c->sub == B_AND || c->sub == B_OR || c->sub == B_XOR || c->sub == B_SHL || c->sub == B_SHR
                             || c->sub == B_SAR || c->sub == B_LT || c->sub == B_LTU)) return 0;
    if ((c->op == O_BIN || c->op == O_BINI || c->op == O_UN || c->op == O_LD) && c->a == R_ZERO) return 0;
    if ((c->op == O_BIN || c->op == O_BINI || c->op == O_UN || c->op == O_MOV) && (c->a == R_SP || c->b == R_SP)) return 0;
    if (c->op == O_BIN && c->b == R_ZERO && c->sub != B_EQ && c->sub != B_NE) return 0;
    if (c->op == O_BR && c->bi && !fits32 (c->bk)) return 0;
    if (c->op == O_BIN && c->shk && (c->sub != B_ADD || c->shk != 1 || c->sha > 3 || c->a == R_ZERO || c->b == R_ZERO)) return 0;
    i++;
  }
  return 1;
}
static void x_mov (int dr, int ar) { if (ar == R_ZERO) ins2 ("xorl", dr, dr); else if (dr != ar) ins2 ("movq", ar, dr); }
static void x_li (int dr, long long c, int form)
{
  if (form == 3) { ins2 ("leaq.p", recs[c]->w[2], dr); return; }   /* (a global's address: its cc_global's target) */
  if (form == 2) ins2 ("cc_li_big", c, dr);   /* (the C layer's forms: movabsq, movq.i) */
  else if (form == 1) ins2 ("li32", c, dr);
  else if (c == 0) ins2 ("xorl", dr, dr);
  else if (c > 0 && c <= 4294967295LL) ins2 ("movl.i", c, dr);
  else if (fits32 (c)) ins2 ("movq.i", c, dr);
  else ins2 ("movabsq", c, dr);
}
/* a memory form: NAME.m (disp32 and a SIB) or the short ones: .m0 .m8 (no SIB), .s0 .s8 (base rsp or r12); suf: r, i or "" */
static void x_mname (char *out, char *name, int base, long long off, char *suf)
{
  int i = 0, j = 0;
  while (name[i]) out[j++] = name[i++];
  out[j++] = '.';
  if (off >= -128 && off <= 127) {
    out[j++] = (base & 7) == 4 ? 's' : 'm';
    out[j++] = off == 0 && (base & 7) != 5 ? '0' : '8';
  } else out[j++] = 'm';
  i = 0; while (suf[i]) out[j++] = suf[i++];
  out[j] = 0;
}
static void x_mem3 (char *name, char *suf, long long a, long long off, int base, long long d)   /* name.m* a? off base d? */
{
  char nm[24];
  x_mname (nm, name, base, off, suf);
  if (d == -2) ins3 (nm, a, off, base);    /* a store: the value first */
  else ins3 (nm, off, base, d);            /* a load or lea: the destination last */
}
static void x_lea (int dr, int base, long long off) { if (off == 0) x_mov (dr, base); else x_mem3 ("leaq", "", 0, off, base, dr); }
static long long x_spnow, x_spbound;
static void x_sp (long long p)   /* sp = FP - p */
{
  if (x_spnow == p) return;
  x_spbound = p;
  x_mem3 ("leaq", "", 0, -p, R_FP, R_SP);
  x_spnow = p;
}
static char *x_ldn (int sz) { switch (sz) { case 1: return "movzbq"; case 2: return "movzwq"; case 4: return "movl"; case 9: return "movsbq"; case 10: return "movswq"; case 12: return "movslq"; } return "movq"; }
static char *x_stn (int sz) { return sz == 1 ? "movb" : sz == 2 ? "movw" : sz == 4 ? "movl" : "movq"; }
static void x_cmp (int ar, int br, int bi, long long bk)   /* the flags of a - b (b: a register, zero, or the number bk) */
{
  if (bi) { if (bk == 0) ins2 ("testq", ar, ar); else ins2 (bk >= -128 && bk <= 127 ? "cmpq.i8" : "cmpq.i", bk, ar); }
  else if (br == R_ZERO) ins2 ("testq", ar, ar);
  else ins2 ("cmpq", br, ar);
}
static void x_setcc (int cc, int dr) { ins1 (xset[cc], dr); ins2 ("movzbl", dr, dr); }
/* dr = ar OP dr's own register; op commutes */
static void x_comm (char *name, int dr, int ar, int br)
{
  if (dr == ar) ins2 (name, br, dr);
  else if (dr == br) ins2 (name, ar, dr);
  else { ins2 ("movq", ar, dr); ins2 (name, br, dr); }
}
static void x_bin (int op, int dr, int ar, int br)
{
  switch (op) {
  case B_ADD:
    if (dr == ar) ins2 ("addq", br, dr);
    else if (dr == br) ins2 ("addq", ar, dr);
    else if ((ar & 7) != 5) ins5 ("leaq.x0", 0, ar, br, 1, dr);   /* (base rbp, r13: disp8) */
    else ins5 ("leaq.x8", 0, ar, br, 1, dr);
    return;
  case B_MUL: x_comm ("imulq", dr, ar, br); return;
  case B_AND: x_comm ("andq", dr, ar, br); return;
  case B_OR: x_comm ("orq", dr, ar, br); return;
  case B_XOR: x_comm ("xorq", dr, ar, br); return;
  case B_SUB:
    if (dr == br && dr != ar) { ins1 ("negq", dr); ins2 ("addq", ar, dr); }
    else { x_mov (dr, ar); ins2 ("subq", br, dr); }
    return;
  case B_SHL: case B_SHR: case B_SAR: {   /* dr is not rcx (clobbered); ar or br may be */
    char *n = op == B_SHL ? "shlq.cl" : op == B_SHR ? "shrq.cl" : "sarq.cl";
    if (br != 1) {
      if (ar == 1 && dr == br) { ins2 ("xchgq", 1, dr); ar = dr; }    /* rcx = the count, dr = the value */
      else if (ar == 1) { ins2 ("movq", ar, dr); ar = dr; ins2 ("movq", br, 1); }
      else ins2 ("movq", br, 1);
    }
    x_mov (dr, ar);
    ins1 (n, dr);
    return;
  }
  case B_DIV: case B_DIVU: case B_REM: case B_REMU: {   /* dr is neither rax nor rdx (clobbered) */
    if (br == 0 || br == 2) {
      if (dr != ar) { ins2 ("movq", br, dr); br = dr; }
      else if (br == 0) { ins2 ("xchgq", 0, dr); br = dr; ar = 0; }   /* rax = the dividend, dr = the divisor */
      else { ins2 ("movq", ar, 0); ar = 0; ins2 ("movq", br, dr); br = dr; }
    }
    if (ar != 0) ins2 ("movq", ar, 0);
    if (op == B_DIV || op == B_REM) { ins0 ("cqo"); ins1 ("idivq", br); }
    else { ins2 ("xorl", 2, 2); ins1 ("divq", br); }
    ins2 ("movq", op == B_DIV || op == B_DIVU ? 0 : 2, dr);
    return;
  }
  default: x_cmp (ar, br, 0, 0); x_setcc (xcc[op], dr); return;
  }
}
static void x_bini (int op, int dr, int ar, long long k)
{
  char *n = 0;
  switch (op) {
  case B_ADD:
    if (dr == ar) { if (k >= -128 && k <= 127) ins2 ("addq.i8", k, dr); else ins2 ("addq.i", k, dr); }
    else x_lea (dr, ar, k);
    return;
  case B_AND: n = "andq"; break;
  case B_OR: n = "orq"; break;
  case B_XOR: n = "xorq"; break;
  case B_SHL: x_mov (dr, ar); ins2 ("shlq.i", k, dr); return;
  case B_SHR: x_mov (dr, ar); ins2 ("shrq.i", k, dr); return;
  case B_SAR: x_mov (dr, ar); ins2 ("sarq.i", k, dr); return;
  default: x_cmp (ar, -1, 1, k); x_setcc (xcc[op], dr); return;
  }
  x_mov (dr, ar);
  if (k >= -128 && k <= 127) { char nm[16]; int i = 0; while (n[i]) { nm[i] = n[i]; i++; } nm[i++] = '.'; nm[i++] = 'i'; nm[i++] = '8'; nm[i] = 0; ins2 (nm, k, dr); }
  else { char nm[16]; int i = 0; while (n[i]) { nm[i] = n[i]; i++; } nm[i++] = '.'; nm[i++] = 'i'; nm[i] = 0; ins2 (nm, k, dr); }
}
static void x_un (int op, int dr, int ar)
{
  switch (op) {
  case U_NEG: x_mov (dr, ar); ins1 ("negq", dr); break;
  case U_INV: x_mov (dr, ar); ins1 ("notq", dr); break;
  case U_BOOL: ins2 ("testq", ar, ar); x_setcc (5, dr); break;
  case U_NOT: ins2 ("testq", ar, ar); x_setcc (4, dr); break;
  case U_I8: ins2 ("movsbq", ar, dr); break;
  case U_I16: ins2 ("movswq", ar, dr); break;
  case U_I32: ins2 ("movslq", ar, dr); break;
  case U_U8: ins2 ("movzbl", ar, dr); break;
  case U_U16: ins2 ("movzwl", ar, dr); break;
  case U_U32: ins2 ("movl", ar, dr); break;
  }
}
static void x_restore (void) { long long k = 0; while (k < nsave) { x_mem3 ("movq", "", 0, -8 * (k + 1), R_FP, saved[k]); k++; } }
/* a jump to a label of ffopt's own: its bytes (rel8 or rel32 from the jump's end), the instruction at ipos[i], start the bytes of it before */
static void x_ownjump (long long i, int cc, long long lab, long long start, int sh)
{
  long long len = cc < 0 ? (sh ? 2 : 5) : (sh ? 2 : 6), rel = measuring ? 0 : mownpos[-1 - lab] - (ipos[i] + start + len);
  if (cc < 0) ins1 ("byte", sh ? 0xeb : 0xe9);
  else if (sh) ins1 ("byte", 0x70 + cc);
  else { ins1 ("byte", 0x0f); ins1 ("byte", 0x80 + cc); }
  if (sh) ins1 ("byte", rel & 255); else ins1 ("word", rel & 0xffffffffLL);
}
static void emit_x64 (void)
{
  long long i = 0;
  xcc[B_EQ] = 4; xcc[B_NE] = 5; xcc[B_LT] = 12; xcc[B_GE] = 13; xcc[B_LE] = 14; xcc[B_GT] = 15;
  xcc[B_LTU] = 2; xcc[B_GEU] = 3; xcc[B_LEU] = 6; xcc[B_GTU] = 7;
  xswap[B_EQ] = B_EQ; xswap[B_NE] = B_NE; xswap[B_LT] = B_GT; xswap[B_GT] = B_LT; xswap[B_LE] = B_GE; xswap[B_GE] = B_LE;
  xswap[B_LTU] = B_GTU; xswap[B_GTU] = B_LTU; xswap[B_LEU] = B_GEU; xswap[B_GEU] = B_LEU;
  x_spnow = 0; x_spbound = 0;
  if (measuring) { ipos = grow (ipos, &iposcap, ncode + 1, 8); iexact = grow (iexact, &iexcap, ncode + 1, 8); }
  while (i < ncode) {
    struct ins *c = &code[i];
    int dr = c->d >= 0 ? rg (c->d) : -1, ar = c->a >= 0 ? rg (c->a) : -1, br = c->b >= 0 ? rg (c->b) : -1;
    long long o0;
    if ((c->op == O_BR || c->op == O_JMP || (c->op == O_LABEL && !c->sub)) && x_spnow != maxdepth + E) x_sp (maxdepth + E);
    if (measuring) { ipos[i] = mpos; iexact[i] = minexact; }
    o0 = measuring ? mpos : opos;
    switch (c->op) {
    case O_ROW: out_rec (recs[c->rec]); break;
    case O_LABEL: out_label (c->c); break;
    case O_ENTRY: { long long k = 0; x_sp (maxdepth + E); while (k < nsave) { x_mem3 ("movq", "r", saved[k], -8 * (k + 1), R_FP, -2); k++; } break; }
    case O_MOV: x_mov (dr, ar); break;
    case O_LI: x_li (dr, c->c, c->sub); break;
    case O_FPA: x_lea (dr, R_FP, fpoff (c->c)); break;
    case O_BIN:
      if (c->shk) ins5 ((ar & 7) != 5 ? "leaq.x0" : "leaq.x8", 0, ar, br, 1LL << c->sha, dr);   /* a + b << sha */
      else if (c->mem) {   /* a OP the word at b + md */
        long long o = br == R_FP ? fpoff (c->md) : c->md;
        int op = c->sub;
        char *n = op == B_ADD ? "addq.m" : op == B_SUB ? "subq.m" : op == B_MUL ? "imulq.m" : op == B_AND ? "andq.m" : op == B_OR ? "orq.m" : op == B_XOR ? "xorq.m" : "cmpq.m";
        if (br == R_FP && o < -x_spbound) x_sp (maxdepth + E);
        if (op >= B_EQ) { ins3 (n, o, br, ar); x_setcc (xcc[op], dr); }
        else if (dr == ar) ins3 (n, o, br, dr);
        else if (dr != br) { ins2 ("movq", ar, dr); ins3 (n, o, br, dr); }
        else {   /* the result's register is the base: the word first */
          x_mem3 ("movq", "", 0, o, br, dr);
          if (op == B_SUB) { ins1 ("negq", dr); ins2 ("addq", ar, dr); }
          else ins2 (op == B_ADD ? "addq" : op == B_MUL ? "imulq" : op == B_AND ? "andq" : op == B_OR ? "orq" : "xorq", ar, dr);
        }
      } else x_bin (c->sub, dr, ar, br);
      break;
    case O_BINI: x_bini (c->sub, dr, ar, c->c); break;
    case O_UN: x_un (c->sub, dr, ar); break;
    case O_LD: {
      long long o = ar == R_FP ? fpoff (c->c) : c->c;
      if (c->gl) { ins2 (c->sub == 4 ? "movl.p" : "movq.p", recs[c->gl - 1]->w[2] + c->c, dr); break; }   /* (a global + c) */
      if (br >= 0) {   /* [a + b << sha + c] */
        char nm[24]; char *s0 = x_ldn (c->sub); int q = 0;
        while (s0[q]) { nm[q] = s0[q]; q++; }
        nm[q++] = '.'; nm[q++] = 'x';
        if (o == 0 && (ar & 7) != 5) nm[q++] = '0'; else if (o >= -128 && o <= 127) nm[q++] = '8';
        nm[q] = 0;
        ins5 (nm, o, ar, br, 1LL << c->sha, dr);
        break;
      }
      if (ar == R_FP && o < -x_spbound) x_sp (maxdepth + E);
      x_mem3 (x_ldn (c->sub), "", 0, o, ar, dr);
      break;
    }
    case O_ST: {
      long long o = br == R_FP ? fpoff (c->c) : c->c;
      if (c->gl) { ins2 (c->sub == 1 ? "movb.pr" : c->sub == 2 ? "movw.pr" : c->sub == 4 ? "movl.pr" : "movq.pr", ar, recs[c->gl - 1]->w[2] + c->c); break; }
      if (br == R_FP && o < -x_spbound) x_sp (maxdepth + E);
      if (ar == R_ZERO) x_mem3 (x_stn (c->sub), "i", 0, o, br, -2);
      else x_mem3 (x_stn (c->sub), "r", ar, o, br, -2);
      break;
    }
    case O_BR: {
      int sub = c->sub, sh = use_short && shortb[i];
      if (c->mem) {   /* a with the word at b + md; or (b zero) the mem bytes at a + md with 0 */
        int base = br == R_ZERO ? ar : br;
        long long o = base == R_FP ? fpoff (c->md) : c->md;
        if (base == R_FP && o < -x_spbound) x_sp (maxdepth + E);
        if (br != R_ZERO) ins3 ("cmpq.m", o, br, ar);
        else { int z = c->mem & 7; ins3 (z == 1 ? "cmpb.mi" : z == 2 ? "cmpw.mi8" : z == 4 ? "cmpl.mi8" : "cmpq.mi8", 0, o, ar); }
      } else {
        if (!c->bi && ar == R_ZERO) { ar = br; br = R_ZERO; sub = xswap[sub]; }
        x_cmp (ar, br, c->bi, c->bk);
      }
      if (c->c < 0) { x_ownjump (i, xcc[sub], c->c, (measuring ? mpos : opos) - o0, sh); break; }
      iop[0] = c->c; itag[0] = 1; out_ins (sh ? xjn8[xcc[sub]] : xjn[xcc[sub]], 1);
      break;
    }
    case O_JMP: {
      int sh = use_short && shortb[i];
      if (c->c < 0) { x_ownjump (i, -1, c->c, 0, sh); break; }
      iop[0] = c->c; itag[0] = 1; out_ins (sh ? "jmp.8" : "jmp", 1); break;
    }
    case O_EXIT: x_restore (); iop[0] = c->c; itag[0] = 1; out_ins ("jmp", 1); break;
    case O_END: x_restore (); break;
    case O_PASS: {
      long long k = 0;
      if (c->sp) x_sp (c->c + E);
      if (c->sub == 1) ins0 ("syscall");
      else while (k < c->nrec) { out_rec (recs[c->rec + k]); k++; }
      break;
    }
    }
    i++;
  }
}

/* ---- arm (targ_abi 1): the same IR in 32 bits, A32's instructions (GNU's operands reversed, the destination last);
   registers by number (32: zero, never a register); lr ffopt's scratch (a constant, an address, a zero); every
   instruction 4 bytes, so a branch to a label of ttpc's is the bytes to it too (b<cond> NUMBER) where all between has
   a size known exactly, else the other branch over a cc_jmp */
static int rcc[NB];   /* the conditions of a OP b after cmp b a (a - b): eq 0 ne 1 hs 2 lo 3 hi 8 ls 9 ge 10 lt 11 gt 12 le 13 */
static char *rbn[14] = { "beq", "bne", "bhs", "blo", "bmi", "bpl", "bvs", "bvc", "bhi", "bls", "bge", "blt", "bgt", "ble" };
static int arm_enc (long long k)   /* A32's immediate of k's low 32 bits: its rotation (even) * 256 + imm8, -1 none */
{
  unsigned int v = (unsigned int) k, x;
  int r = 0;
  while (r < 32) {
    x = r ? (v << r) | (v >> (32 - r)) : v;   /* imm8 rotated right by r is v */
    if (x < 256) return r * 256 + (int) x;
    r += 2;
  }
  return -1;
}
static long long r_lim (int sz) { return sz == 2 || sz == 9 || sz == 10 ? 255 : 4095; }   /* a load's or store's offset */
/* arm's IR checked before the emitter: what it cannot make (lr the one scratch) */
static int arm_ok (void)
{
  long long i = 0;
  while (i < ncode) {
    struct ins *c = &code[i];
    int op = c->op;
    if (op != O_NOP && op != O_ROW && op != O_LABEL && op != O_PASS && op != O_ENTRY && (c->d == R_SP || c->a == R_SP || c->b == R_SP)) return 0;
    if (op == O_BIN && (c->shk || c->mem || c->a == R_ZERO || (c->b == R_ZERO && c->sub != B_EQ && c->sub != B_NE))) return 0;
    if ((op == O_BINI || op == O_UN || op == O_LD) && c->a == R_ZERO) return 0;
    if (op == O_LD && c->b >= 0) return 0;
    if (op == O_BINI && !(c->sub == B_ADD || c->sub == B_AND || c->sub == B_OR || c->sub == B_XOR || c->sub == B_LT || c->sub == B_LTU
                          || ((c->sub == B_SHL || c->sub == B_SHR || c->sub == B_SAR) && c->c >= 0 && c->c < 32))) return 0;
    if (op == O_ST && c->b == R_ZERO) return 0;
    if (op == O_ST && c->a == R_ZERO) { long long o = c->b == R_FP ? fpoff (c->c) : c->c; if (o < -r_lim (c->sub) || o > r_lim (c->sub)) return 0; }
    if (op == O_BR && c->mem) return 0;
    if (op == O_FLG && (c->d == R_ZERO || (c->sub == F_CMPEQ && (c->a == R_ZERO || c->ai)) || (c->a == R_ZERO && (c->b == R_ZERO || c->bi)))) return 0;
    i++;
  }
  return 1;
}
static void r_li (int dr, long long c, int form)   /* the C layer's own forms (li32's, cc_li_big's: movw, movt), else the shortest */
{
  unsigned int v = (unsigned int) c;
  int e;
  if (form == 0 && v < 65536) { ins2 ("movw", v, dr); return; }
  if (form == 0 && (e = arm_enc (c)) >= 0) { ins3 ("movi", e >> 8, e & 255, dr); return; }
  if (form == 0 && (e = arm_enc (~c)) >= 0) { ins3 ("mvni", e >> 8, e & 255, dr); return; }
  ins2 ("movw", v & 65535, dr); ins2 ("movt", v >> 16, dr);
}
static void r_mov (int dr, int ar) { if (ar == R_ZERO) ins3 ("movi", 0, 0, dr); else if (dr != ar) ins2 ("mov", ar, dr); }
static long long r_spnow, r_spbound;
static void r_sp (long long p)   /* sp = FP - p */
{
  int e;
  if (r_spnow == p) return;
  r_spbound = p;
  if ((e = arm_enc (p)) >= 0) ins4 ("subi", e >> 8, e & 255, R_FP, R_SP);
  else { r_li (R_SCR, p, 0); ins3 ("sub", R_SCR, R_FP, R_SP); }
  r_spnow = p;
}
static void r_addk (int dr, int ar, long long k)   /* dr = ar + k */
{
  int e;
  if ((e = arm_enc (k)) >= 0) ins4 ("addi", e >> 8, e & 255, ar, dr);
  else if ((e = arm_enc (-k)) >= 0) ins4 ("subi", e >> 8, e & 255, ar, dr);
  else if (dr != ar) { r_li (dr, k, 0); ins3 ("add", dr, ar, dr); }
  else { r_li (R_SCR, k, 0); ins3 ("add", R_SCR, ar, dr); }
}
/* a load (st 0) or store of sz's bytes at base + off: the offset's form; FP's past it from sp; else base + lr */
static void r_mem (int sz, int st, int reg, int base, long long off)
{
  char *n = st ? (sz == 1 ? "strb" : sz == 2 ? "strh" : "str") : (sz == 1 ? "ldrb" : sz == 2 ? "ldrh" : sz == 9 ? "ldrsb" : sz == 10 ? "ldrsh" : "ldr");
  long long lim = r_lim (sz);
  char nm[16];
  int q = 0;
  if (off >= -lim && off <= lim) { ins3 (n, off, base, reg); return; }
  if (base == R_FP) { long long k = off + r_spnow; if (k >= 0 && k <= lim) { ins3 (n, k, R_SP, reg); return; } }
  r_li (R_SCR, off, 0);
  while (n[q]) { nm[q] = n[q]; q++; }
  nm[q++] = 'r'; nm[q] = 0;
  if (lim == 4095) ins4 (nm, 0, R_SCR, base, reg); else ins3 (nm, R_SCR, base, reg);
}
static void r_cmpk (int ar, long long k)   /* the flags of a - k */
{
  int e;
  if ((e = arm_enc (k)) >= 0) ins3 ("cmpi", e >> 8, e & 255, ar);
  else if ((e = arm_enc (-k)) >= 0) ins3 ("cmni", e >> 8, e & 255, ar);
  else { r_li (R_SCR, k, 0); ins2 ("cmp", R_SCR, ar); }
}
static void r_cmp (int ar, int br, int bi, long long bk)   /* the flags of a - b (b: a register, zero, or the number bk) */
{
  if (bi) r_cmpk (ar, bk);
  else if (br == R_ZERO && ar == R_ZERO) ins2 ("cmp", R_SCR, R_SCR);   /* (0 - 0 as x - x) */
  else if (br == R_ZERO) ins3 ("cmpi", 0, 0, ar);
  else if (ar == R_ZERO) ins4 ("rsbsi", 0, 0, br, R_SCR);
  else ins2 ("cmp", br, ar);
}
static void r_setcc (int cc, int dr) { ins3 ("movi", 0, 0, dr); ins4 ("movi.if", cc, 0, 1, dr); }
static void r_bin (int op, int dr, int ar, int br)
{
  switch (op) {
  case B_ADD: ins3 ("add", br, ar, dr); break;
  case B_SUB: ins3 ("sub", br, ar, dr); break;
  case B_MUL: ins3 ("mul", br, ar, dr); break;
  case B_DIV: ins3 ("sdiv", br, ar, dr); break;
  case B_DIVU: ins3 ("udiv", br, ar, dr); break;
  case B_REM: ins3 ("sdiv", br, ar, R_SCR); ins4 ("mls", ar, br, R_SCR, dr); break;
  case B_REMU: ins3 ("udiv", br, ar, R_SCR); ins4 ("mls", ar, br, R_SCR, dr); break;
  case B_AND: ins3 ("and", br, ar, dr); break;
  case B_OR: ins3 ("orr", br, ar, dr); break;
  case B_XOR: ins3 ("eor", br, ar, dr); break;
  case B_SHL: ins3 ("lsl", br, ar, dr); break;   /* (by the amount's low byte, as the C layer's) */
  case B_SHR: ins3 ("lsr", br, ar, dr); break;
  case B_SAR: ins3 ("asr", br, ar, dr); break;
  default: r_cmp (ar, br, 0, 0); r_setcc (rcc[op], dr); break;
  }
}
static void r_logk (char *ni, char *nr, int dr, int ar, long long k)   /* dr = ar OP k: OPi, else k in a register */
{
  int e = arm_enc (k);
  if (e >= 0) { ins4 (ni, e >> 8, e & 255, ar, dr); return; }
  if (ni[0] == 'a' && (e = arm_enc (~k)) >= 0) { ins4 ("bici", e >> 8, e & 255, ar, dr); return; }
  if (dr != ar) { r_li (dr, k, 0); ins3 (nr, dr, ar, dr); }
  else { r_li (R_SCR, k, 0); ins3 (nr, R_SCR, ar, dr); }
}
static void r_bini (int op, int dr, int ar, long long k)
{
  switch (op) {
  case B_ADD: r_addk (dr, ar, k); return;
  case B_AND: r_logk ("andi", "and", dr, ar, k); return;
  case B_OR: r_logk ("orri", "orr", dr, ar, k); return;
  case B_XOR: r_logk ("eori", "eor", dr, ar, k); return;
  case B_SHL: if (k == 0) r_mov (dr, ar); else ins3 ("lsli", k, ar, dr); return;
  case B_SHR: if (k == 0) r_mov (dr, ar); else ins3 ("lsri", k, ar, dr); return;
  case B_SAR: if (k == 0) r_mov (dr, ar); else ins3 ("asri", k, ar, dr); return;
  default: r_cmpk (ar, k); r_setcc (rcc[op], dr); return;
  }
}
static void r_un (int op, int dr, int ar)
{
  switch (op) {
  case U_NEG: ins4 ("rsbi", 0, 0, ar, dr); break;
  case U_INV: ins2 ("mvn", ar, dr); break;
  case U_BOOL: ins4 ("subsi", 0, 0, ar, dr); ins4 ("movi.if", 1, 0, 1, dr); break;   /* dr = a; 1 where a is not 0 */
  case U_NOT: ins2 ("clz", ar, dr); ins3 ("lsri", 5, dr, dr); break;
  case U_I8: ins3 ("sxtb", 0, ar, dr); break;
  case U_I16: ins3 ("sxth", 0, ar, dr); break;
  case U_U8: ins3 ("uxtb", 0, ar, dr); break;
  case U_U16: ins3 ("uxth", 0, ar, dr); break;
  default: r_mov (dr, ar); break;   /* (32 bits: I32, U32 the value) */
  }
}
/* the flags' chain (O_FLG): d -1 into lr */
static void r_flgk (char *n, char *nk, int inv, int ar, long long k, int d)   /* d = a OP k: n's form, nk's of -k (~k: inv) */
{
  int e = arm_enc (k);
  if (e >= 0) { ins4 (n, e >> 8, e & 255, ar, d); return; }
  e = arm_enc (inv ? ~k : -k);
  if (e >= 0 && (inv || (k & 4294967295LL) != 0)) { ins4 (nk, e >> 8, e & 255, ar, d); return; }
  r_li (R_SCR, k, 0);
  { char nm[16]; int q = 0; while (n[q + 1]) { nm[q] = n[q]; q++; } nm[q] = 0; ins3 (nm, R_SCR, ar, d); }   /* (the form without its i) */
}
static void r_flg (struct ins *c, int dr, int ar, int br)
{
  int d = dr >= 0 ? dr : R_SCR, e, sub = c->sub, bi = c->bi, ai = c->ai;
  long long k = c->bk;
  if (!bi && !ai && br == R_ZERO) { bi = 1; k = 0; }
  if (!bi && !ai && ar == R_ZERO) {
    if (sub == F_ADDS || sub == F_ADC) { bi = 1; k = 0; ar = br; }
    else { ai = 1; k = 0; ar = br; }
  }
  if (ai) {   /* k - a */
    char *n = sub == F_SUBS || sub == F_CMP ? "rsbsi" : sub == F_SBC ? "rsci" : "rscsi";
    e = arm_enc (k);
    if (e >= 0) ins4 (n, e >> 8, e & 255, ar, sub == F_CMP ? R_SCR : d);
    else { r_li (R_SCR, k, 0); ins3 (sub == F_SUBS || sub == F_CMP ? "subs" : sub == F_SBC ? "sbc" : "sbcs", ar, R_SCR, sub == F_CMP ? R_SCR : d); }
    return;
  }
  switch (sub) {
  case F_ADDS: if (bi) r_flgk ("addsi", "subsi", 0, ar, k, d); else ins3 ("adds", br, ar, d); break;
  case F_SUBS: if (bi) r_flgk ("subsi", "addsi", 0, ar, k, d); else ins3 ("subs", br, ar, d); break;
  case F_ADC:
    if (bi) r_flgk ("adci", "sbci", 1, ar, k, d);
    else if (c->shk == 3) ins4 ("adc.asr", c->sha, br, ar, d);
    else ins3 ("adc", br, ar, d);
    break;
  case F_SBC: if (bi) r_flgk ("sbci", "adci", 1, ar, k, d); else ins3 ("sbc", br, ar, d); break;
  case F_SBCS: if (bi) r_flgk ("sbcsi", "adcsi", 1, ar, k, d); else ins3 ("sbcs", br, ar, d); break;
  case F_CMP: if (bi) r_cmpk (ar, k); else ins2 ("cmp", br, ar); break;
  case F_CMPEQ:
    if (bi && (e = arm_enc (k)) >= 0) ins4 ("cmpi.if", 0, e >> 8, e & 255, ar);
    else if (bi) { r_li (R_SCR, k, 0); ins3 ("cmp.if", 0, R_SCR, ar); }
    else ins3 ("cmp.if", 0, br, ar);
    break;
  case F_SET: r_setcc (rcc[c->c], dr); break;
  }
}
static long long r_savemask (void) { long long m = 0, k = 0; while (k < nsave) { m |= 1LL << saved[k]; k++; } return m; }
/* the saves: stmdb FP's (the lowest register lowest), FP - 4 * nsave .. FP - 4 */
static void r_restore (void) { if (nsave) ins2 ("ldmdb", r_savemask (), R_FP); }
static int r_sppass (struct ins *c)   /* a pass that moves sp below the C layer's (push, pop, cc_zero's): sp home first */
{
  struct pinfo *p;
  if ((c->uses >> 13) & 1) return 1;
  p = c->rec >= 0 ? plook (rname (recs[c->rec])) : 0;
  return p && p->code == P_ZERO;
}
static void emit_arm (void)
{
  long long i = 0;
  rcc[B_EQ] = 0; rcc[B_NE] = 1; rcc[B_GEU] = 2; rcc[B_LTU] = 3; rcc[B_GTU] = 8; rcc[B_LEU] = 9;
  rcc[B_GE] = 10; rcc[B_LT] = 11; rcc[B_GT] = 12; rcc[B_LE] = 13;
  xswap[B_EQ] = B_EQ; xswap[B_NE] = B_NE; xswap[B_LT] = B_GT; xswap[B_GT] = B_LT; xswap[B_LE] = B_GE; xswap[B_GE] = B_LE;
  xswap[B_LTU] = B_GTU; xswap[B_GTU] = B_LTU; xswap[B_LEU] = B_GEU; xswap[B_GEU] = B_LEU;
  r_spnow = 0; r_spbound = 0;
  if (measuring) { ipos = grow (ipos, &iposcap, ncode + 1, 8); iexact = grow (iexact, &iexcap, ncode + 1, 8); }
  while (i < ncode) {
    struct ins *c = &code[i];
    int dr = c->d >= 0 ? rg (c->d) : -1, ar = c->a >= 0 ? rg (c->a) : -1, br = c->b >= 0 ? rg (c->b) : -1;
    long long o0;
    if ((c->op == O_BR || c->op == O_JMP || (c->op == O_LABEL && !c->sub)) && r_spnow != maxdepth + E) r_sp (maxdepth + E);
    if (measuring) { ipos[i] = mpos; iexact[i] = minexact; }
    o0 = measuring ? mpos : opos;
    switch (c->op) {
    case O_ROW: out_rec (recs[c->rec]); break;
    case O_LABEL: out_label (c->c); break;
    case O_ENTRY: r_sp (maxdepth + E); if (nsave) ins2 ("stmdb", r_savemask (), R_FP); break;
    case O_MOV: r_mov (dr, ar); break;
    case O_LI: r_li (dr, c->c, c->sub); break;
    case O_FPA: {   /* FP - p; past the immediates' reach from sp, r_spnow bytes below FP */
      long long o = fpoff (c->c), k = o + r_spnow;
      if (arm_enc (o) < 0 && arm_enc (-o) < 0 && k >= 0 && arm_enc (k) >= 0) r_addk (dr, R_SP, k); else r_addk (dr, R_FP, o);
      break;
    }
    case O_BIN: r_bin (c->sub, dr, ar, br); break;
    case O_BINI: r_bini (c->sub, dr, ar, c->c); break;
    case O_UN: r_un (c->sub, dr, ar); break;
    case O_FLG: r_flg (c, dr, ar, br); break;
    case O_LD: {
      long long o = ar == R_FP ? fpoff (c->c) : c->c;
      if (ar == R_FP && o < -r_spbound) r_sp (maxdepth + E);
      r_mem (c->sub, 0, dr, ar, o);
      break;
    }
    case O_ST: {
      long long o = br == R_FP ? fpoff (c->c) : c->c;
      if (br == R_FP && o < -r_spbound) r_sp (maxdepth + E);
      if (ar == R_ZERO) { r_mov (R_SCR, R_ZERO); ar = R_SCR; }
      r_mem (c->sub, 1, ar, br, o);
      break;
    }
    case O_BR: {
      int sub = c->sub;
      long long st;
      if (!c->flg) {
        if (!c->bi && ar == R_ZERO && br != R_ZERO) { ar = br; br = R_ZERO; sub = xswap[sub]; }
        r_cmp (ar, br, c->bi, c->bk);
      }
      st = (measuring ? mpos : opos) - o0;
      if (c->c < 0 || (use_short && shortb[i])) {   /* the bytes to the label, from the branch + 8 */
        long long t = c->c < 0 ? mownpos[-1 - c->c] : labpos (c->c);
        iop[0] = measuring ? 0 : t - (ipos[i] + st) - 8; itag[0] = 0; out_ins (rbn[rcc[sub]], 1);
      } else {   /* the other branch over the jump */
        iop[0] = 0; itag[0] = 0; out_ins (rbn[rcc[negc[sub]]], 1);
        iop[0] = c->c; itag[0] = 1; out_ins ("cc_jmp", 1);
      }
      break;
    }
    case O_JMP:
      if (c->c < 0) { iop[0] = measuring ? 0 : mownpos[-1 - c->c] - ipos[i] - 8; itag[0] = 0; out_ins ("b", 1); break; }
      iop[0] = c->c; itag[0] = 1; out_ins ("cc_jmp", 1); break;
    case O_EXIT: r_restore (); iop[0] = c->c; itag[0] = 1; out_ins ("cc_jmp", 1); break;
    case O_END: r_restore (); break;
    case O_PASS: {
      long long k = 0;
      if (c->sp == 1) r_sp (c->c + E);
      else if (r_spnow != maxdepth + E && (c->sp || r_sppass (c))) r_sp (maxdepth + E);
      if (c->ai) ins0 (twin_name (rname (recs[c->rec])));
      else if (c->sub == 1) { iop[0] = 0; itag[0] = 0; out_ins ("svc", 1); }   /* the system call alone: r0..r7 set above */
      else while (k < c->nrec) { out_rec (recs[c->rec + k]); k++; }
      break;
    }
    }
    i++;
  }
}

/* ---- a dump of the IR on stderr (ffopt-dump: its name ends in -dump) */
static int dumping, stating, identity;
static long long limit = -1, *lims, nlim, limcap;
static void dstr (char *t) { cp_write (2, (unsigned char *) t, slen (t)); }
static void dnum (long long v)
{
  char t[24]; int l = 0; unsigned long long u = v < 0 ? -(unsigned long long) v : (unsigned long long) v;
  if (v < 0) dstr ("-");
  do { t[l++] = (char) ('0' + u % 10); u /= 10; } while (u);
  while (l) { char q[2]; q[0] = t[--l]; q[1] = 0; dstr (q); }
}
static char *opn[] = { "nop", "row", "label", "jmp", "br", "exit", "end", "entry", "mov", "li", "fpa", "bin", "bini", "un", "ld", "st", "ldc", "stc", "sync", "pass", "flg" };
static void dreg (int r) { if (r < 0) { dstr (" -"); return; } dstr (r >= VBASE ? " v" : " r"); dnum (r >= VBASE ? r - VBASE : r); }
static void dump_ir (char *title, int colours)
{
  long long i = 0;
  dstr ("== "); dstr (title); dstr ("\n");
  while (i < ncode) {
    struct ins *c = &code[i];
    if (c->op != O_NOP) {
      dnum (i); dstr (": "); dstr (opn[c->op]); dstr ("."); dnum (c->sub);
      dreg (c->d); dreg (c->a); dreg (c->b); dstr (" c="); dnum (c->c);
      if (c->shk) { dstr (" sh"); dnum (c->shk); dstr (":"); dnum (c->sha); }
      if (c->bi) { dstr (" #"); dnum (c->bk); }
      if (c->ai) { dstr (" #a"); dnum (c->bk); }
      if (c->flg) dstr (" flags");
      if (c->gl) { dstr (" @g"); dnum (c->gl - 1); }
      if (c->op == O_PASS) { dstr (" "); dstr (rname (recs[c->rec])); }
      if (colours) { dstr (" |"); if (c->d >= VBASE) { dstr (" d:"); dnum (color[c->d]); } if (c->a >= VBASE) { dstr (" a:"); dnum (color[c->a]); } if (c->b >= VBASE) { dstr (" b:"); dnum (color[c->b]); } }
      dstr ("\n");
    }
    i++;
  }
}

/* ---- functions once cut into regions (a flush inside the body, as in pass 1 only): never optimised, so that both passes make the same bytes */
static long long *cut;
static long long ncut, cutcap;
static int was_cut (long long epi_)
{
  long long i = 0;
  while (i < ncut) { if (cut[i] == epi_) return 1; i++; }
  return 0;
}
static void note_cut (void)
{
  long long e;
  if (nrec < 1 || recs[0]->kind != 8) return;
  if (recs[0]->w[0] == 2 && recs[nrec - 1]->kind == 8 && recs[nrec - 1]->w[0] == 4) return;
  e = recs[0]->w[2];
  if (was_cut (e)) return;
  cut = grow (cut, &cutcap, ncut + 1, 8);
  cut[ncut++] = e;
}

/* ---- one message */
static long long nmsg, nopt, ntried;
static int optimise (void)
{
  long long round, W;
  long long flags;
  int tries = 0;
  fail = 0; why = 0; ntried = 0; nown = 0; nxrec = 0;
  note_cut ();
  if (nrec < 2 || recs[0]->kind != 8 || recs[0]->w[0] != 2 || recs[nrec - 1]->kind != 8 || recs[nrec - 1]->w[0] != 4) return 0;
  if (was_cut (recs[0]->w[2])) { why = "cut into regions before"; return 0; }
  if (limit >= 0) {   /* a dev build named ...-limN...: the first N functions only (bisecting a fault) */
    long long i = 0, e = recs[0]->w[2];
    while (i < nlim && lims[i] != e) i++;
    if (i == nlim) { if (nlim >= limit) { why = "past the limit"; return 0; } lims = grow (lims, &limcap, nlim + 1, 8); lims[nlim++] = e; }
  }
  flags = recs[0]->w[3];
  frames = (flags & 768) != 0;
  is_void = (flags & 1024) != 0;
  /* the code past the body reads cleanups' locals where the C layer put them: no frame top there (callee-saved colours, spills) */
  if (!setup_target ((int) (flags & 255), !frames && recs[nrec - 1]->w[1] == 0)) return 0;
  ntried = 1;
  nforced = 0;
  while (1) {
    if (!build ()) return 0;
    dead_labels ();
    find_blocks ();
    live_dce ();
    promote ();
    entry_loads ();
    live_dce ();
    webs ();
    if (sizes_ok ()) break;
    if (++tries > 4) { bail ("cells of mixed sizes"); return 0; }
  }
  liveness ();
  local_opts ();
  narrow ();
  live_dce ();
  { int t = 0, m = 0; while (t < 4 && reassoc () > 0) { t++; m = 1; } if (m) { find_blocks (); liveness (); local_opts (); live_dce (); } }
  { int t = 0; while (t < 4 && licm () > 0) t++; }
  if (cur_abi == 2) { find_blocks (); a64_fuse (); }
  if (cur_abi == 3) { find_blocks (); x86_fuse (); }
  if (cur_abi == 3 || cur_abi == 4) gfold ();
  if (RCALL & (1 << cur_abi)) rcall ();
  if (dumping) {
    long long k = 0;
    dstr ("== cells\n");
    while (k < ncell) { dnum (cells[k].off); dstr (":"); dnum (cells[k].size); if (cells[k].bad) dstr (" bad"); if (cells[k].esc) dstr (" esc"); if (cells[k].var >= 0) { dstr (" v"); dnum (cells[k].var - VBASE); } dstr ("\n"); k++; }
    dump_ir ("before the allocation", 0);
  }
  if (checking) verify_ir ();
  nspill = 0;
  nospill = grow (nospill, &nscap, VBASE + nvreg + 1, (long long) sizeof (int));
  zero (nospill, (VBASE + nvreg + 1) * (long long) sizeof (int));
  K = ncorder;
  round = 0;
  while (1) {
    int sp;
    find_blocks ();
    liveness ();
    nn = VBASE + nvreg;
    if (nn > 6000) { bail ("too many registers"); return 0; }
    nospill = grow (nospill, &nscap, nn + 1, (long long) sizeof (int));
    ra_alloc ();
    build_graph ();
    remat_costs ();
    sp = colour_graph ();
    if (sp == 0) break;
    if (++round > 6) { bail ("spills do not end"); return 0; }
    if (cleanups) { bail ("spills where cleanups follow the body"); return 0; }
    rewrite_spills ();
  }
  if (dumping) dump_ir ("allocated", 1);
  if (checking) { verify_ir (); verify_alloc (); }
  jumps ();
  if (dumping) dump_ir ("jumps", 1);
  if (cur_abi == 1) maxdepth = (maxdepth + 7) & ~7LL;   /* (arm: sp at home 8-aligned for calls) */
  if (sys_fixed & CALLEE & ~ALLOCM) { bail ("arm: a system call where no callee-saved register is taken"); return 0; }
  {
    int r = 0, u;
    long long used = 0;
    u = VBASE; while (u < nn) { if (color[u] >= 0) used |= 1LL << color[u]; u++; }
    used |= sys_fixed;   /* (arm: r4..r7 a system call loads, saved as the colours are) */
    nsave = 0;
    while (r < NPH) { if ((used & CALLEE) & (1LL << r)) saved[nsave++] = r; r++; }
    E = (WB * (nsave + nspill) + 15) & ~15LL;
  }
  use_short = 0;
  W = cur_abi == 3 ? 110 : cur_abi == 1 ? 30000000 : 4000;   /* a short branch's reach, measured from its start */
  rotate ();
  if (cur_abi == 3 && !x_ok ()) { bail ("x86_64: an operand without a form"); return 0; }
  if (cur_abi == 1 && !arm_ok ()) { bail ("arm: an operand without a form"); return 0; }
  if (checking && cur_abi == 1) verify_flags ();
  /* the branches whose label is in reach (by a measure with every branch long) made short; then measured again,
     so that the numbers of the branches back to ffopt's own labels are the bytes as they will be */
  {
    long long x = 0;
    measure ();
    shortb = grow (shortb, &shortcap, ncode + 1, 1);
    while (x < ncode) {   /* (x86_64: jmp too; rel8, from the jump's end: 110 bytes, a compare before it; arm: a branch to a
                             label of ttpc's with all between of a size known exactly) */
      long long t = code[x].op == O_BR || (cur_abi == 3 && code[x].op == O_JMP) ? labpos (code[x].c) : -1, dist = t - ipos[x];
      if (cur_abi == 1) shortb[x] = code[x].op == O_BR && code[x].c >= 0 && t >= 0 && labex (code[x].c) == iexact[x];
      else shortb[x] = t >= 0 && dist >= -W && dist <= W;
      x++;
    }
    use_short = 1;
    measure ();
    x = 0;
    while (x < ncode) {
      if ((code[x].op == O_BR || code[x].op == O_JMP) && code[x].c < 0) {
        long long k = -1 - code[x].c, off = k < 64 ? mownpos[k] - ipos[x] : 0;
        if (k >= 64 || mownpos[k] < 0 || mownex[k] != iexact[x] || off < -1000000 || off > 1000000
            || ((code[x].op == O_BR || cur_abi == 3) && shortb[x] && (off < -W || off > W))) { bail (OWN_NOT_EXACT); return 0; }
      }
      if (cur_abi == 1 && code[x].op == O_BR && code[x].c >= 0 && shortb[x] && labex (code[x].c) != iexact[x]) { bail (OWN_NOT_EXACT); return 0; }
      x++;
    }
  }
  if (cur_abi == 2) emit_a64 (); else if (cur_abi == 3) emit_x64 (); else if (cur_abi == 1) emit_arm (); else emit_rv ();
  return 1;
}
static void measure (void)
{
  long long x = 0;
  mlabpos = grow (mlabpos, &mlabcap, nlab + 1, 8);
  mlabex = grow (mlabex, &mlabexcap, nlab + 1, 8);
  mlabn = nlab;
  while (x < nlab) mlabpos[x++] = -1;
  x = 0; while (x < 64) mownpos[x++] = -1;
  shortb = grow (shortb, &shortcap, ncode + 1, 1);
  measuring = 1; mpos = 0; minexact = 0;
  if (cur_abi == 2) emit_a64 (); else if (cur_abi == 3) emit_x64 (); else if (cur_abi == 1) emit_arm (); else emit_rv ();
  measuring = 0;
}

/* ---- the pipes */
static long long get (unsigned char *p, long long n)
{
  long long got = 0;
  while (got < n) {
    long long r = op_read (0, p + got, n - got);
    if (r < 0) stop ("its input cannot be read");
    if (r == 0) break;
    got += r;
  }
  return got;
}
static void put (unsigned char *p, long long n)
{
  long long done = 0;
  while (done < n) {
    long long r = cp_write (1, p + done, n - done);
    if (r <= 0) stop ("its output cannot be written");
    done += r;
  }
}

int ffopt_main (int argc, char **argv)
{
  unsigned char head[8];
  unsigned char *in = 0;
  long long incap = 0;
  if (argc != 1) stop ("no arguments: ttpc -O2 runs it, the records on its stdin, its answer on its stdout (tools/dev/opt/opt.c)");
  { char *a = argv[0]; long long l = slen (a); checking = l >= 6 && streq (a + l - 6, "-check"); dumping = l >= 5 && streq (a + l - 5, "-dump"); if (dumping) checking = 1;
    stating = l >= 5 && streq (a + l - 5, "-stat"); if (stating) checking = 1;
    identity = l >= 3 && streq (a + l - 3, "-id");
    { long long i = 0; while (i + 4 <= l) { if (a[i] == '-' && a[i + 1] == 'l' && a[i + 2] == 'i' && a[i + 3] == 'm') { long long j = i + 4; limit = 0; while (a[j] >= '0' && a[j] <= '9') { limit = limit * 10 + a[j] - '0'; j++; } } i++; } } }
  ptab_init ();
  sizetab_init ();
  while (1) {
    long long n, got = get (head, 8);
    if (got == 0) return 0;
    if (got < 8) stop ("a message cut short");
    n = rd_word (head);
    if (n < 0 || n > 1073741824 || (n & 7)) stop ("a message of a length out of range");
    in = grow (in, &incap, n + 8, 1);
    if (get (in, n) < n) stop ("a message cut short");
    parse (in, n);
    nmsg++;
    olen = 0;
    oword (0);
    strict_own = 0;
    if (!identity && (optimise () || (why && streq (why, OWN_NOT_EXACT) && (strict_own = 1, olen = 0, oword (0), optimise ())))) {
      nopt++; if (stating) dstr ("ffopt-stat: opt\n");
    }
    else {
      if (stating) { dstr ("ffopt-stat: id "); dstr (why ? why : ntried ? "-" : "region"); dstr ("\n"); }
      if (dumping && why) {   /* the records up to where it failed */
        long long k = bail_rec - 40;
        dstr ("== id: "); dstr (why); dstr (" at record "); dnum (bail_rec); dstr ("\n");
        if (k < 0) k = 0;
        while (k <= bail_rec + 3 && k < nrec) {
          dnum (k); dstr (" kind "); dnum (recs[k]->kind);
          if (recs[k]->kind == 1 || recs[k]->kind == 4) { dstr (" "); dstr (rname (recs[k])); dstr (" "); dnum (recs[k]->w[2]); dstr (" "); dnum (recs[k]->w[3]); if (rstr (recs[k])) { dstr (" "); dstr (rstr (recs[k])); } }
          else if (recs[k]->kind == 2) { dstr (" label "); dnum (recs[k]->w[0]); }
          dstr ("\n"); k++;
        }
      } olen = 8; { long long i = 0; while (i < nrec) { out_rec (recs[i]); i++; } } }
    put_word (ob, olen - 8);
    put (ob, olen);
  }
}
