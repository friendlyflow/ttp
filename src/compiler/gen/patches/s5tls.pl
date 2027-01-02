# s5tls.pl: tlsplace predicts the thread locals reached after the TLS image, and the end of the first pass checks the guess
# (lane S5, the user's choice of 2026-12-30), after libfold.pl.
#
#   A thread local the code reaches only after the image (dataplace's globals: _dlfcn_hook -> __dlopen, __dlerror ->
#   _dlerror_run -> __libc_dlerror_result) was put off after tlsplace, and the first pass ran again (tls_redo): in 12
#   of 18 runs of the survey (glibc stdlib and string, zlib, curl, coreutils, openssl; riscv64 and x86_64), a third of
#   the time of the run. The second attempt calls tlsplace at the same place of the library list (tls_vars + 32768,
#   kept) and its image holds the thread locals of the list from there in list order, so the late ones come last, in
#   the order the first attempt added them to the list.
#
#   Now, in the first pass's first attempt (pass 1, tls_redo + 8 zero), tlsplace guesses them (tpmax, tpred): from the
#   globals put off for dataplace (data_vars) the trees are walked breadth first, children in their order, each name
#   (a letter or _ first; no word, op or type name, as libsym skips them) looked up as library C looks it up (libfind,
#   lib_grp the page of the definition walked: its own group's names first), what libsym adds to the list (no alias,
#   weak, struct, enum or union, nor a definition without children); a definition of a library page (libgrp) not in the list nor seen yet is walked in its
#   turn, and kept as a guess when it is a thread local (istls). Compiling a guess must add nothing to the list, so
#   the list after a wrong guess is today's: where a guess's own tree names a definition not in the list (its value
#   &res, a function's address, a type), there are no guesses at all, as today. The guesses count in the image's alignment
#   (tlsmax, gdalign) and are compiled last into the image (tpput, at T2), without a place in the list: the list keeps
#   the order of today. At the end of the library (cc_library's P9) tpchk compares: the thread locals the list got
#   after the image, in its order, must be the guesses, in theirs, and no guess may have added to the list; else
#   tls_redo is set, and the first pass runs again without guesses, as today. A guess too few is put off as today
#   (T8). So the output is that of today's second attempt, byte for byte, or the first pass runs again as today.
#
#   tp_st: +0 on (guesses placed, to check), +8 bad, +16 the list's count before the guesses were compiled, +24 its
#   count at tpred, +32 the number of guesses, +40 the guesses (4094), +32792 lib_grp kept while tpred walks. tp_set: the definitions seen (2^18 of 8 bytes,
#   by address; full: no guesses), tp_q the walk's queue, tp_stk its stack of nodes. Written only by the first attempt
#   of the first pass (one process: -j forks at the second pass); nothing is written on a hit.
our ($t, $tf); do "$ENV{PATCHLIB}" or die $@;

once(\$t, "  idx_own2:\n", "  tp_st:\n    reserve\n      32800\n  tp_set:\n    reserve\n      2097152\n  tp_q:\n    reserve\n      1048576\n  tp_stk:\n    reserve\n      4194304\n  idx_own2:\n", 'idx_own2');

edit(\$t, 'tlsplace',
  asm(10, "call tlsmax\n") => asm(10, "call tpmax\n"),
  asm(8, "T2:\n    sd 8 zero s4\n") => asm(8, "T2:\n    call tpput\n    sd 8 zero s4\n"));
edit(\$t, 'cc_library', asm(8, "P9:\n    call irelplace\n") => asm(8, "P9:\n    call tpchk\n    call irelplace\n"));

my ($from, $to) = find(\$t, 'cc/5');
substr($t, $to, 0) = join '',
  "      comment\n        tpmax: tlsmax with the guessed thread locals (tpred) in, in the first attempt of the first pass; else as tlsmax. Guesses made: on and bad until tpput has compiled them (s5tls.pl)\n",
  fn('tpmax', "
    enter3
    la tp_st s4
    sd 0 zero s4
    sd 32 zero s4
    la pass t0
    ld 0 t0 t0
    li 1 t1
    bne rel:M8 t1 t0
    la tls_redo t0
    ld 8 t0 t0
    bnez M8 t0
    call tpred
    bnez M7 a0
    sd 32 zero s4
    j M8
M7:
    ld 32 s4 t0
    beqz M8 t0
    li 1 t0
    sd 0 t0 s4
    sd 8 t0 s4
    ld 24 s4 t0
    sd 16 t0 s4
M8:
    call tlsmax
    mv a0 s5
    li 0 s6
M2:
    ld 32 s4 t0
    bgeu rel:M3 t0 s6
    slli 3 s6 t1
    add t1 s4 t1
    ld 40 t1 a0
    call gdalign
    bgeu rel:M4 a0 s5
    mv a0 s5
M4:
    addi 1 s6 s6
    j M2
M3:
    addi -64 s5 t1
    la tls_d t0
    sd 0 t1 t0
    mv s5 a0
    leave3
", 6),
  "      comment\n        tpred: the thread locals the code will reach after the image, guessed: a0 1 (tp_st + 32, + 40), 0 none (a table full) (s5tls.pl)\n",
  fn('tpred', "
    enter8
    la tp_st s11
    sd 32 zero s11
    la lib_grp t0
    ld 0 t0 t1
    li32 32792 t2
    add t2 s11 t2
    sd 0 t1 t2
    la tp_set t0
    li32 2097152 t1
    add t0 t1 t1
C1:
    sd 0 zero t0
    addi 8 t0 t0
    bltu rel:C1 t1 t0
    call libbase
    mv a0 s6
    ld 0 s6 t0
    sd 24 t0 s11
    li 0 s7
C2:
    ld 24 s11 t0
    bgeu rel:C3 t0 s7
    slli 3 s7 t1
    add t1 s6 t1
    ld 32 t1 a0
    li 0 a1
    call tpadd
    bltz CF a0
    addi 1 s7 s7
    j C2
C3:
    li 0 s9
    la data_vars t0
    ld 0 t0 t1
    li 0 t2
C4:
    bgeu rel:C5 t1 t2
    addi 1 t2 t2
    slli 3 t2 t3
    add t3 t0 t3
    ld 0 t3 t4
    la tp_q t5
    slli 3 s9 t6
    add t6 t5 t6
    sd 0 t4 t6
    addi 1 s9 s9
    j C4
C5:
    li 0 s10
B1:
    bgeu rel:B9 s9 s10
    la tp_q t0
    slli 3 s10 t1
    add t1 t0 t1
    ld 0 t1 a0
    addi 1 s10 s10
    la tp_stk t0
    sd 0 a0 t0
    mv a0 s7
    call istls
    bnez W8 a0
    li 0 s7
W8:
    la tp_stk t0
    ld 0 t0 a0
    call libgrp
    la lib_grp t0
    sd 0 a0 t0
    li 1 s8
W1:
    beqz B1 s8
    addi -1 s8 s8
    la tp_stk t0
    slli 3 s8 t1
    add t1 t0 t1
    ld 0 t1 s6
    lbu NODE_content_len s6 s5
    beqz W5 s5
    ld NODE_content s6 s4
    lbu 0 s4 t0
    li 95 t1
    beq rel:W2 t1 t0
    li 32 t1
    or t1 t0 t0
    addi -97 t0 t0
    li 26 t1
    bgeu rel:W5 t1 t0
W2:
    mv s6 a0
    call kwof
    bgez W5 a0
    mv s6 a0
    call opof
    bgez W5 a0
    mv s6 a0
    la cc_tynames a1
    call lookup
    bgez W5 a0
    mv s4 a0
    mv s5 a1
    call libfind
    beqz W5 a0
    mv a0 s5
    call libgrp
    beqz W5 a0
    mv s5 a0
    call defkw
    li KW_alias t0
    beq rel:W5 t0 a0
    li KW_weak t0
    beq rel:W5 t0 a0
    mv s5 a0
    call isdef
    bnez W5 a0
    lbu NODE_children_len s5 t0
    beqz W5 t0
    mv s5 a0
    li 1 a1
    call tpadd
    bltz CF a0
    beqz W5 a0
    beqz W7 s7
    beq rel:W5 s5 s7
    j CF
W7:
    li 1 t0
    bne rel:W5 t0 a0
    mv s5 a0
    call istls
    beqz W3 a0
    ld 32 s11 t0
    li32 4094 t1
    bgeu rel:CF t1 t0
    slli 3 t0 t2
    add t2 s11 t2
    sd 40 s5 t2
    addi 1 t0 t0
    sd 32 t0 s11
W3:
    li32 131072 t1
    bgeu rel:CF t1 s9
    la tp_q t0
    slli 3 s9 t2
    add t2 t0 t2
    sd 0 s5 t2
    addi 1 s9 s9
W5:
    lbu NODE_children_len s6 t0
    ld NODE_children s6 t1
W6:
    beqz W1 t0
    addi -1 t0 t0
    li32 524288 t2
    bgeu rel:CF t2 s8
    slli 3 t0 t3
    add t3 t1 t3
    ld 0 t3 t4
    la tp_stk t5
    slli 3 s8 t6
    add t6 t5 t6
    sd 0 t4 t6
    addi 1 s8 s8
    j W6
B9:
    li 1 s4
    j B8
CF:
    li 0 s4
B8:
    li32 32792 t2
    add t2 s11 t2
    ld 0 t2 t1
    la lib_grp t0
    sd 0 t1 t0
    mv s4 a0
    leave8
", 6),
  "      comment\n        tpadd: the node a0 into tp_set with the mark a1 (0 of the list, 1 seen by the walk): a0 1 new, 0 there of the list, 2 there seen, -1 full (s5tls.pl)\n",
  fn('tpadd', "
    srli 4 a0 t0
    srli 21 a0 t1
    xor t1 t0 t0
    li32 262143 t2
    and t2 t0 t0
    la tp_set t3
    li32 4096 t4
A1:
    slli 3 t0 t1
    add t3 t1 t1
    ld 0 t1 t5
    beqz A2 t5
    li -2 t6
    and t6 t5 t6
    beq rel:A3 t6 a0
    addi 1 t0 t0
    and t2 t0 t0
    addi -1 t4 t4
    bnez A1 t4
    li -1 a0
    ret
A2:
    or a1 a0 t5
    sd 0 t5 t1
    li 1 a0
    ret
A3:
    andi 1 t5 t5
    slli 1 t5 a0
    ret
", 6),
  "      comment\n        tpput: the guessed thread locals compiled last into the image, at tlsplace's T2 (bad where the list got one since tpred); the list's count kept for tpchk (s5tls.pl)\n",
  fn('tpput', "
    enter5
    la tp_st s4
    ld 0 s4 t0
    beqz P9 t0
    sd 8 zero s4
    call libbase
    mv a0 s5
    ld 24 s4 s6
P5:
    ld 0 s5 t0
    bgeu rel:P6 t0 s6
    slli 3 s6 t1
    add t1 s5 t1
    ld 32 t1 t2
    li 0 t3
P7:
    ld 32 s4 t4
    bgeu rel:P8 t4 t3
    slli 3 t3 t5
    add t5 s4 t5
    ld 40 t5 t5
    bne rel:P4 t5 t2
    li 1 t6
    sd 8 t6 s4
P4:
    addi 1 t3 t3
    j P7
P8:
    addi 1 s6 s6
    j P5
P6:
    ld 0 s5 t0
    sd 16 t0 s4
    li 0 s6
P2:
    ld 32 s4 t0
    bgeu rel:P3 t0 s6
    slli 3 s6 t1
    add t1 s4 t1
    ld 40 t1 a0
    call ccg
    addi 1 s6 s6
    j P2
P3:
    call libbase
    ld 0 a0 t0
    ld 16 s4 t1
    beq rel:P9 t1 t0
    li 1 t2
    sd 8 t2 s4
P9:
    leave5
", 6),
  "      comment\n        tpchk: at the library's end, the guesses checked: the thread locals the list got after them must be the guesses in order, else tls_redo (s5tls.pl)\n",
  fn('tpchk', "
    enter5
    la tp_st s4
    ld 0 s4 t0
    beqz K9 t0
    sd 0 zero s4
    ld 8 s4 s6
    call libbase
    mv a0 s5
    ld 16 s4 s7
    li 0 s8
K1:
    ld 0 s5 t0
    bgeu rel:K5 t0 s7
    slli 3 s7 t1
    add t1 s5 t1
    ld 32 t1 a0
    call istls
    beqz K4 a0
    ld 32 s4 t0
    bgeu rel:K3 t0 s8
    slli 3 s7 t1
    add t1 s5 t1
    ld 32 t1 t2
    slli 3 s8 t1
    add t1 s4 t1
    ld 40 t1 t3
    beq rel:K2 t3 t2
K3:
    li 1 s6
K2:
    addi 1 s8 s8
K4:
    addi 1 s7 s7
    j K1
K5:
    ld 32 s4 t0
    beq rel:K6 t0 s8
    li 1 s6
K6:
    beqz K9 s6
    la tls_redo t0
    li 1 t1
    sd 0 t1 t0
K9:
    leave5
", 6);
save();
